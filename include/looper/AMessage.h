#pragma once

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <variant>
#include <vector>

#include "looper/Errors.h"

namespace android {

class AHandler;
class ALooper;
class AReplyToken;
class MessagePool;

class AMessage : public std::enable_shared_from_this<AMessage> {
public:
    struct SizeValue {
        size_t value;
    };

    struct PointerValue {
        std::uintptr_t value;
    };

    using Value = std::variant<int32_t, int64_t, SizeValue, PointerValue, float, double,
                               std::string, std::shared_ptr<void>, std::shared_ptr<AMessage>>;

    struct Item {
        std::string name;
        Value value;
    };

    static std::shared_ptr<AMessage> obtain();
    static std::shared_ptr<AMessage> obtain(uint32_t what, const std::shared_ptr<AHandler>& handler);
    static std::shared_ptr<AMessage> obtain(uint32_t what, int32_t handlerID,
                                            const std::shared_ptr<ALooper>& looper);

    uint32_t what() const;
    void setWhat(uint32_t what);

    void setTarget(const std::shared_ptr<AHandler>& handler);
    void setTarget(int32_t handlerID, const std::shared_ptr<ALooper>& looper);
    int32_t targetID() const;

    status_t post(int64_t delayUs = 0);

    void setInt32(const std::string& name, int32_t value);
    bool findInt32(const std::string& name, int32_t* value) const;

    void setInt64(const std::string& name, int64_t value);
    bool findInt64(const std::string& name, int64_t* value) const;

    void setSize(const std::string& name, size_t value);
    bool findSize(const std::string& name, size_t* value) const;

    void setFloat(const std::string& name, float value);
    bool findFloat(const std::string& name, float* value) const;

    void setDouble(const std::string& name, double value);
    bool findDouble(const std::string& name, double* value) const;

    void setString(const std::string& name, const std::string& value);
    bool findString(const std::string& name, std::string* value) const;

    void setPointer(const std::string& name, void* value);
    bool findPointer(const std::string& name, void** value) const;

    void setMessage(const std::string& name, const std::shared_ptr<AMessage>& value);
    bool findMessage(const std::string& name, std::shared_ptr<AMessage>* value) const;

    void setObject(const std::string& name, const std::shared_ptr<void>& value);
    bool findObject(const std::string& name, std::shared_ptr<void>* value) const;

    std::shared_ptr<AMessage> dup() const;

    std::shared_ptr<AReplyToken> senderAwaitsResponse();
    status_t postAndAwaitResponse(std::shared_ptr<AMessage>* response);
    status_t postReply(const std::shared_ptr<AReplyToken>& replyToken);

private:
    friend class MessagePool;
    AMessage();
    void reset();

    Item* findItem(const std::string& name);
    const Item* findItem(const std::string& name) const;

    uint32_t mWhat = 0;
    int32_t mTargetId = 0;
    std::weak_ptr<ALooper> mLooper;
    std::weak_ptr<AHandler> mTarget;
    std::vector<Item> mItems;
    std::shared_ptr<AReplyToken> mReplyToken;
};

class AReplyToken : public std::enable_shared_from_this<AReplyToken> {
public:
    status_t awaitResponse(std::shared_ptr<AMessage>* response);
    void setResponse(const std::shared_ptr<AMessage>& response);

private:
    std::mutex mMutex;
    std::condition_variable mCond;
    bool mReplied = false;
    std::shared_ptr<AMessage> mResponse;
};

} // namespace android
