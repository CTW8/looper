#include "looper/AHandler.h"

#include "looper/ALooper.h"

namespace android {

int32_t AHandler::id() const {
    return mID;
}

std::shared_ptr<ALooper> AHandler::looper() const {
    return mLooper.lock();
}

void AHandler::setName(const std::string& name) {
    mName = name;
}

const std::string& AHandler::name() const {
    return mName;
}

void AHandler::setID(int32_t id, const std::shared_ptr<ALooper>& looper) {
    mID = id;
    mLooper = looper;
}

} // namespace android
