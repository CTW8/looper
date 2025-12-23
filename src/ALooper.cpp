#include "looper/ALooper.h"

#include <chrono>

#include "looper/AHandler.h"
#include "looper/AMessage.h"

namespace android {

std::shared_ptr<ALooper> ALooper::create() {
    return std::shared_ptr<ALooper>(new ALooper());
}

ALooper::ALooper() = default;

ALooper::~ALooper() {
    stop();
}

void ALooper::setName(const std::string& name) {
    std::lock_guard<std::mutex> lock(mMutex);
    mName = name;
}

const std::string& ALooper::name() const {
    return mName;
}

status_t ALooper::start(bool runOnCallingThread) {
    std::unique_lock<std::mutex> lock(mMutex);
    if (mRunning) {
        return INVALID_OPERATION;
    }

    mStop = false;
    mRunning = true;

    if (runOnCallingThread) {
        mThreadId = std::this_thread::get_id();
        lock.unlock();
        loop();
        return OK;
    }

    mThread = std::thread([this]() {
        {
            std::lock_guard<std::mutex> threadLock(mMutex);
            mThreadId = std::this_thread::get_id();
        }
        loop();
    });

    return OK;
}

void ALooper::stop() {
    {
        std::lock_guard<std::mutex> lock(mMutex);
        if (!mRunning) {
            return;
        }
        mStop = true;
        mCond.notify_all();
    }

    if (mThread.joinable() && mThreadId != std::this_thread::get_id()) {
        mThread.join();
    }

    std::lock_guard<std::mutex> lock(mMutex);
    mRunning = false;
    mThreadId = std::thread::id();
}

int32_t ALooper::registerHandler(const std::shared_ptr<AHandler>& handler) {
    if (!handler) {
        return 0;
    }

    auto self = weak_from_this().lock();
    if (!self) {
        return 0;
    }

    std::lock_guard<std::mutex> lock(mMutex);
    if (handler->id() != 0) {
        auto existing = handler->looper();
        if (existing && existing.get() == this) {
            return handler->id();
        }
        return 0;
    }

    int32_t id = mNextHandlerId++;
    mHandlers[id] = handler;
    handler->setID(id, self);
    return id;
}

status_t ALooper::unregisterHandler(int32_t handlerID) {
    std::shared_ptr<AHandler> handler;
    {
        std::lock_guard<std::mutex> lock(mMutex);
        auto it = mHandlers.find(handlerID);
        if (it == mHandlers.end()) {
            return NAME_NOT_FOUND;
        }
        handler = it->second.lock();
        mHandlers.erase(it);
    }

    if (handler) {
        handler->setID(0, nullptr);
    }

    return OK;
}

status_t ALooper::post(const std::shared_ptr<AMessage>& msg, int64_t delayUs) {
    if (!msg) {
        return BAD_VALUE;
    }

    int64_t whenUs = nowUs();
    if (delayUs > 0) {
        whenUs += delayUs;
    }

    {
        std::lock_guard<std::mutex> lock(mMutex);
        if (mStop && !mRunning) {
            return INVALID_OPERATION;
        }
        Event event;
        event.whenUs = whenUs;
        event.seq = mNextSeq++;
        event.message = msg;
        mQueue.push(event);
    }

    mCond.notify_all();
    return OK;
}

bool ALooper::isRunningOnCurrentThread() const {
    std::lock_guard<std::mutex> lock(mMutex);
    return mThreadId == std::this_thread::get_id();
}

bool ALooper::EventCompare::operator()(const Event& a, const Event& b) const {
    if (a.whenUs != b.whenUs) {
        return a.whenUs > b.whenUs;
    }
    return a.seq > b.seq;
}

void ALooper::loop() {
    for (;;) {
        std::shared_ptr<AMessage> msg;

        {
            std::unique_lock<std::mutex> lock(mMutex);
            for (;;) {
                if (mStop) {
                    return;
                }

                if (mQueue.empty()) {
                    mCond.wait(lock);
                    continue;
                }

                const Event& event = mQueue.top();
                int64_t now = nowUs();
                if (now < event.whenUs) {
                    mCond.wait_for(lock, std::chrono::microseconds(event.whenUs - now));
                    continue;
                }

                msg = event.message;
                mQueue.pop();
                break;
            }
        }

        if (msg) {
            deliverMessage(msg);
        }
    }
}

void ALooper::deliverMessage(const std::shared_ptr<AMessage>& msg) {
    if (!msg) {
        return;
    }

    std::shared_ptr<AHandler> handler;
    {
        std::lock_guard<std::mutex> lock(mMutex);
        int32_t targetID = msg->targetID();
        if (targetID == 0) {
            return;
        }

        auto it = mHandlers.find(targetID);
        if (it == mHandlers.end()) {
            return;
        }

        handler = it->second.lock();
        if (!handler) {
            mHandlers.erase(it);
            return;
        }
    }

    handler->onMessageReceived(msg);
}

int64_t ALooper::nowUs() {
    using clock = std::chrono::steady_clock;
    auto now = std::chrono::duration_cast<std::chrono::microseconds>(clock::now().time_since_epoch());
    return now.count();
}

} // namespace android
