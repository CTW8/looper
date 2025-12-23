#pragma once

#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "looper/Errors.h"

namespace android {

class AHandler;
class AMessage;

class ALooper : public std::enable_shared_from_this<ALooper> {
public:
    static std::shared_ptr<ALooper> create();
    ALooper();
    ~ALooper();

    void setName(const std::string& name);
    const std::string& name() const;

    status_t start(bool runOnCallingThread = false);
    void stop();

    int32_t registerHandler(const std::shared_ptr<AHandler>& handler);
    status_t unregisterHandler(int32_t handlerID);

    status_t post(const std::shared_ptr<AMessage>& msg, int64_t delayUs);

    bool isRunningOnCurrentThread() const;

private:
    struct Event {
        int64_t whenUs = 0;
        uint64_t seq = 0;
        std::shared_ptr<AMessage> message;
    };

    struct EventCompare {
        bool operator()(const Event& a, const Event& b) const;
    };

    void loop();
    void deliverMessage(const std::shared_ptr<AMessage>& msg);
    static int64_t nowUs();

    mutable std::mutex mMutex;
    std::condition_variable mCond;

    std::priority_queue<Event, std::vector<Event>, EventCompare> mQueue;
    std::unordered_map<int32_t, std::weak_ptr<AHandler>> mHandlers;

    std::thread mThread;
    std::thread::id mThreadId;
    bool mRunning = false;
    bool mStop = false;

    std::string mName;
    int32_t mNextHandlerId = 1;
    uint64_t mNextSeq = 1;
};

} // namespace android
