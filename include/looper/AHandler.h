#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace android {

class ALooper;
class AMessage;

class AHandler : public std::enable_shared_from_this<AHandler> {
public:
    virtual ~AHandler() = default;

    virtual void onMessageReceived(const std::shared_ptr<AMessage>& msg) = 0;

    int32_t id() const;
    std::shared_ptr<ALooper> looper() const;

    void setName(const std::string& name);
    const std::string& name() const;

private:
    friend class ALooper;
    void setID(int32_t id, const std::shared_ptr<ALooper>& looper);

    int32_t mID = 0;
    std::weak_ptr<ALooper> mLooper;
    std::string mName;
};

} // namespace android
