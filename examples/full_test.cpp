#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "looper/AHandler.h"
#include "looper/ALooper.h"
#include "looper/AMessage.h"
#include "looper/Errors.h"

namespace {

using Clock = std::chrono::steady_clock;

constexpr uint32_t kWhatImmediate = 1;
constexpr uint32_t kWhatImmediate2 = 2;
constexpr uint32_t kWhatDelayed = 3;
constexpr uint32_t kWhatPing = 4;
constexpr uint32_t kWhatPong = 5;

int64_t nowUs() {
    auto now = std::chrono::duration_cast<std::chrono::microseconds>(Clock::now().time_since_epoch());
    return now.count();
}

struct TestState {
    std::mutex mutex;
    std::condition_variable cond;
    int immediateCount = 0;
    int delayedCount = 0;
    bool delayedOk = false;
    bool pingReceived = false;
    int32_t lastImmediateValue = 0;
};

class TestHandler final : public android::AHandler {
public:
    explicit TestHandler(TestState* state) : mState(state) {}

    void onMessageReceived(const std::shared_ptr<android::AMessage>& msg) override {
        if (!msg || !mState) {
            return;
        }

        std::unique_lock<std::mutex> lock(mState->mutex);
        switch (msg->what()) {
            case kWhatImmediate: {
                int32_t value = 0;
                msg->findInt32("value", &value);
                mState->lastImmediateValue = value;
                mState->immediateCount++;
                break;
            }
            case kWhatImmediate2: {
                mState->immediateCount++;
                break;
            }
            case kWhatDelayed: {
                int64_t sentUs = 0;
                msg->findInt64("sent_us", &sentUs);
                int64_t delayUs = nowUs() - sentUs;
                mState->delayedOk = delayUs >= 80000;
                mState->delayedCount++;
                break;
            }
            case kWhatPing: {
                mState->pingReceived = true;
                int32_t value = 0;
                msg->findInt32("value", &value);

                auto replyToken = msg->senderAwaitsResponse();
                auto reply = android::AMessage::obtain();
                reply->setWhat(kWhatPong);
                reply->setInt32("value", value + 1);
                reply->postReply(replyToken);
                break;
            }
            default:
                break;
        }

        lock.unlock();
        mState->cond.notify_all();
    }

private:
    TestState* mState;
};

int waitFor(TestState& state, int immediateTarget, int delayedTarget, int timeoutMs) {
    std::unique_lock<std::mutex> lock(state.mutex);
    return state.cond.wait_for(lock, std::chrono::milliseconds(timeoutMs), [&] {
        return state.immediateCount >= immediateTarget && state.delayedCount >= delayedTarget;
    });
}

} // namespace

int main() {
    int failed = 0;
    auto check = [&](bool condition, const std::string& name) {
        if (!condition) {
            std::cout << "FAIL: " << name << '\n';
            failed++;
        }
    };

    auto msg = android::AMessage::obtain();
    check(msg != nullptr, "obtain message");
    msg->setWhat(123);
    check(msg->what() == 123, "set/get what");

    msg->setInt32("i32", 11);
    int32_t i32 = 0;
    check(msg->findInt32("i32", &i32) && i32 == 11, "set/find int32");
    check(!msg->findString("i32", nullptr), "find wrong type fails");

    msg->setInt64("i64", 22);
    int64_t i64 = 0;
    check(msg->findInt64("i64", &i64) && i64 == 22, "set/find int64");

    msg->setSize("size", 33);
    size_t sizeValue = 0;
    check(msg->findSize("size", &sizeValue) && sizeValue == 33, "set/find size");

    msg->setFloat("f", 1.25f);
    float f = 0.0f;
    check(msg->findFloat("f", &f) && f > 1.24f && f < 1.26f, "set/find float");

    msg->setDouble("d", 2.5);
    double d = 0.0;
    check(msg->findDouble("d", &d) && d > 2.49 && d < 2.51, "set/find double");

    msg->setString("s", "hello");
    std::string s;
    check(msg->findString("s", &s) && s == "hello", "set/find string");

    int pointerValue = 1234;
    msg->setPointer("ptr", &pointerValue);
    void* rawPtr = nullptr;
    check(msg->findPointer("ptr", &rawPtr) && rawPtr == &pointerValue, "set/find pointer");

    auto nested = android::AMessage::obtain();
    nested->setInt32("nested", 77);
    msg->setMessage("msg", nested);
    std::shared_ptr<android::AMessage> nestedOut;
    check(msg->findMessage("msg", &nestedOut) && nestedOut, "set/find message");

    int32_t nestedValue = 0;
    check(nestedOut && nestedOut->findInt32("nested", &nestedValue) && nestedValue == 77,
          "nested message value");

    struct Widget {
        explicit Widget(int valueIn, std::string tagIn) : value(valueIn), tag(std::move(tagIn)) {}
        int value = 0;
        std::string tag;
        int sum(int add) const { return value + add; }
    };

    auto widget = std::make_shared<Widget>(99, "unit");
    msg->setObject("obj", std::static_pointer_cast<void>(widget));
    std::shared_ptr<void> objOut;
    check(msg->findObject("obj", &objOut) && objOut, "set/find object");

    auto widgetOut = std::static_pointer_cast<Widget>(objOut);
    check(widgetOut && widgetOut->value == 99 && widgetOut->tag == "unit", "object fields");
    check(widgetOut && widgetOut->sum(1) == 100, "object method");

    auto dup = msg->dup();
    std::string dupStr;
    check(dup && dup->findString("s", &dupStr) && dupStr == "hello", "dup message");

    auto looper = android::ALooper::create();
    looper->setName("full_test_looper");

    TestState state;
    auto handler = std::make_shared<TestHandler>(&state);
    check(looper->registerHandler(handler) != 0, "register handler");
    check(looper->start(false) == android::OK, "start looper");

    auto immediate = android::AMessage::obtain(kWhatImmediate, handler);
    immediate->setInt32("value", 7);
    check(immediate->post() == android::OK, "post immediate");

    auto immediate2 = android::AMessage::obtain();
    immediate2->setWhat(kWhatImmediate2);
    immediate2->setTarget(handler->id(), looper);
    check(immediate2->post() == android::OK, "post immediate via id");

    auto delayed = android::AMessage::obtain(kWhatDelayed, handler);
    delayed->setInt64("sent_us", nowUs());
    check(delayed->post(100000) == android::OK, "post delayed");

    check(waitFor(state, 2, 1, 2000), "wait for async messages");
    check(state.lastImmediateValue == 7, "immediate payload");
    check(state.delayedOk, "delayed timing");

    auto ping = android::AMessage::obtain(kWhatPing, handler);
    ping->setInt32("value", 41);
    std::shared_ptr<android::AMessage> response;
    check(ping->postAndAwaitResponse(&response) == android::OK, "post and await response");
    check(response && response->what() == kWhatPong, "response what");

    int32_t responseValue = 0;
    check(response && response->findInt32("value", &responseValue) && responseValue == 42,
          "response payload");

    {
        std::unique_lock<std::mutex> lock(state.mutex);
        check(state.pingReceived, "handler received ping");
    }

    looper->stop();

    if (failed == 0) {
        std::cout << "ALL TESTS PASSED" << '\n';
        return 0;
    }

    std::cout << "FAILED: " << failed << " test(s)" << '\n';
    return 1;
}
