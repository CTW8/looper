#include "looper/AMessage.h"

#include <algorithm>

#include "looper/AHandler.h"
#include "looper/ALooper.h"

namespace android {

class MessagePool {
public:
    AMessage* obtain() {
        std::lock_guard<std::mutex> lock(mMutex);
        if (!mFree.empty()) {
            AMessage* msg = mFree.back();
            mFree.pop_back();
            msg->reset();
            return msg;
        }
        return new AMessage();
    }

    void recycle(AMessage* msg) {
        if (!msg) {
            return;
        }
        msg->reset();

        std::lock_guard<std::mutex> lock(mMutex);
        if (mFree.size() < mMax) {
            mFree.push_back(msg);
        } else {
            delete msg;
        }
    }

private:
    std::mutex mMutex;
    std::vector<AMessage*> mFree;
    size_t mMax = 256;
};

namespace {

MessagePool& pool() {
    static MessagePool instance;
    return instance;
}

} // namespace

AMessage::AMessage() = default;

void AMessage::reset() {
    mWhat = 0;
    mTargetId = 0;
    mLooper.reset();
    mTarget.reset();
    mItems.clear();
    mReplyToken.reset();
}

std::shared_ptr<AMessage> AMessage::obtain() {
    AMessage* raw = pool().obtain();
    return std::shared_ptr<AMessage>(raw, [](AMessage* msg) { pool().recycle(msg); });
}

std::shared_ptr<AMessage> AMessage::obtain(uint32_t what, const std::shared_ptr<AHandler>& handler) {
    auto msg = obtain();
    msg->mWhat = what;
    msg->setTarget(handler);
    return msg;
}

std::shared_ptr<AMessage> AMessage::obtain(uint32_t what, int32_t handlerID,
                                           const std::shared_ptr<ALooper>& looper) {
    auto msg = obtain();
    msg->mWhat = what;
    msg->setTarget(handlerID, looper);
    return msg;
}

uint32_t AMessage::what() const {
    return mWhat;
}

void AMessage::setWhat(uint32_t what) {
    mWhat = what;
}

void AMessage::setTarget(const std::shared_ptr<AHandler>& handler) {
    mTarget = handler;
    if (handler) {
        mTargetId = handler->id();
        mLooper = handler->looper();
    } else {
        mTargetId = 0;
        mLooper.reset();
    }
}

void AMessage::setTarget(int32_t handlerID, const std::shared_ptr<ALooper>& looper) {
    mTargetId = handlerID;
    mLooper = looper;
    mTarget.reset();
}

int32_t AMessage::targetID() const {
    return mTargetId;
}

status_t AMessage::post(int64_t delayUs) {
    auto looper = mLooper.lock();
    if (!looper) {
        auto handler = mTarget.lock();
        if (handler) {
            looper = handler->looper();
            mLooper = looper;
            mTargetId = handler->id();
        }
    }

    if (!looper) {
        return NO_INIT;
    }
    if (mTargetId == 0) {
        return BAD_VALUE;
    }

    if (delayUs < 0) {
        delayUs = 0;
    }

    return looper->post(shared_from_this(), delayUs);
}

void AMessage::setInt32(const std::string& name, int32_t value) {
    Item* item = findItem(name);
    if (item) {
        item->value = value;
        return;
    }
    mItems.push_back({name, value});
}

bool AMessage::findInt32(const std::string& name, int32_t* value) const {
    const Item* item = findItem(name);
    if (!item) {
        return false;
    }
    const auto* val = std::get_if<int32_t>(&item->value);
    if (!val) {
        return false;
    }
    if (value) {
        *value = *val;
    }
    return true;
}

void AMessage::setInt64(const std::string& name, int64_t value) {
    Item* item = findItem(name);
    if (item) {
        item->value = value;
        return;
    }
    mItems.push_back({name, value});
}

bool AMessage::findInt64(const std::string& name, int64_t* value) const {
    const Item* item = findItem(name);
    if (!item) {
        return false;
    }
    const auto* val = std::get_if<int64_t>(&item->value);
    if (!val) {
        return false;
    }
    if (value) {
        *value = *val;
    }
    return true;
}

void AMessage::setSize(const std::string& name, size_t value) {
    Item* item = findItem(name);
    if (item) {
        item->value = SizeValue{value};
        return;
    }
    mItems.push_back({name, SizeValue{value}});
}

bool AMessage::findSize(const std::string& name, size_t* value) const {
    const Item* item = findItem(name);
    if (!item) {
        return false;
    }
    const auto* val = std::get_if<SizeValue>(&item->value);
    if (!val) {
        return false;
    }
    if (value) {
        *value = val->value;
    }
    return true;
}

void AMessage::setFloat(const std::string& name, float value) {
    Item* item = findItem(name);
    if (item) {
        item->value = value;
        return;
    }
    mItems.push_back({name, value});
}

bool AMessage::findFloat(const std::string& name, float* value) const {
    const Item* item = findItem(name);
    if (!item) {
        return false;
    }
    const auto* val = std::get_if<float>(&item->value);
    if (!val) {
        return false;
    }
    if (value) {
        *value = *val;
    }
    return true;
}

void AMessage::setDouble(const std::string& name, double value) {
    Item* item = findItem(name);
    if (item) {
        item->value = value;
        return;
    }
    mItems.push_back({name, value});
}

bool AMessage::findDouble(const std::string& name, double* value) const {
    const Item* item = findItem(name);
    if (!item) {
        return false;
    }
    const auto* val = std::get_if<double>(&item->value);
    if (!val) {
        return false;
    }
    if (value) {
        *value = *val;
    }
    return true;
}

void AMessage::setString(const std::string& name, const std::string& value) {
    Item* item = findItem(name);
    if (item) {
        item->value = value;
        return;
    }
    mItems.push_back({name, value});
}

bool AMessage::findString(const std::string& name, std::string* value) const {
    const Item* item = findItem(name);
    if (!item) {
        return false;
    }
    const auto* val = std::get_if<std::string>(&item->value);
    if (!val) {
        return false;
    }
    if (value) {
        *value = *val;
    }
    return true;
}

void AMessage::setPointer(const std::string& name, void* value) {
    Item* item = findItem(name);
    PointerValue encoded{reinterpret_cast<std::uintptr_t>(value)};
    if (item) {
        item->value = encoded;
        return;
    }
    mItems.push_back({name, encoded});
}

bool AMessage::findPointer(const std::string& name, void** value) const {
    const Item* item = findItem(name);
    if (!item) {
        return false;
    }
    const auto* val = std::get_if<PointerValue>(&item->value);
    if (!val) {
        return false;
    }
    if (value) {
        *value = reinterpret_cast<void*>(val->value);
    }
    return true;
}

void AMessage::setMessage(const std::string& name, const std::shared_ptr<AMessage>& value) {
    Item* item = findItem(name);
    if (item) {
        item->value = value;
        return;
    }
    mItems.push_back({name, value});
}

bool AMessage::findMessage(const std::string& name, std::shared_ptr<AMessage>* value) const {
    const Item* item = findItem(name);
    if (!item) {
        return false;
    }
    const auto* val = std::get_if<std::shared_ptr<AMessage>>(&item->value);
    if (!val) {
        return false;
    }
    if (value) {
        *value = *val;
    }
    return true;
}

void AMessage::setObject(const std::string& name, const std::shared_ptr<void>& value) {
    Item* item = findItem(name);
    if (item) {
        item->value = value;
        return;
    }
    mItems.push_back({name, value});
}

bool AMessage::findObject(const std::string& name, std::shared_ptr<void>* value) const {
    const Item* item = findItem(name);
    if (!item) {
        return false;
    }
    const auto* val = std::get_if<std::shared_ptr<void>>(&item->value);
    if (!val) {
        return false;
    }
    if (value) {
        *value = *val;
    }
    return true;
}

std::shared_ptr<AMessage> AMessage::dup() const {
    auto msg = obtain();
    msg->mWhat = mWhat;
    msg->mTargetId = mTargetId;
    msg->mLooper = mLooper;
    msg->mTarget = mTarget;
    msg->mItems = mItems;
    return msg;
}

std::shared_ptr<AReplyToken> AMessage::senderAwaitsResponse() {
    if (!mReplyToken) {
        mReplyToken = std::make_shared<AReplyToken>();
    }
    return mReplyToken;
}

status_t AMessage::postAndAwaitResponse(std::shared_ptr<AMessage>* response) {
    if (!response) {
        return BAD_VALUE;
    }
    auto token = senderAwaitsResponse();
    status_t err = post();
    if (err != OK) {
        return err;
    }
    return token->awaitResponse(response);
}

status_t AMessage::postReply(const std::shared_ptr<AReplyToken>& replyToken) {
    if (!replyToken) {
        return BAD_VALUE;
    }
    replyToken->setResponse(shared_from_this());
    return OK;
}

AMessage::Item* AMessage::findItem(const std::string& name) {
    auto it = std::find_if(mItems.begin(), mItems.end(), [&](const Item& item) {
        return item.name == name;
    });
    if (it == mItems.end()) {
        return nullptr;
    }
    return &(*it);
}

const AMessage::Item* AMessage::findItem(const std::string& name) const {
    auto it = std::find_if(mItems.begin(), mItems.end(), [&](const Item& item) {
        return item.name == name;
    });
    if (it == mItems.end()) {
        return nullptr;
    }
    return &(*it);
}

status_t AReplyToken::awaitResponse(std::shared_ptr<AMessage>* response) {
    if (!response) {
        return BAD_VALUE;
    }
    std::unique_lock<std::mutex> lock(mMutex);
    mCond.wait(lock, [&] { return mReplied; });
    *response = mResponse;
    return OK;
}

void AReplyToken::setResponse(const std::shared_ptr<AMessage>& response) {
    {
        std::lock_guard<std::mutex> lock(mMutex);
        if (mReplied) {
            return;
        }
        mReplied = true;
        mResponse = response;
    }
    mCond.notify_all();
}

} // namespace android
