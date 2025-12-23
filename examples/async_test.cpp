#include <chrono>
#include <iostream>
#include <thread>

#include "looper/AHandler.h"
#include "looper/ALooper.h"
#include "looper/AMessage.h"
#include "looper/Errors.h"

namespace {

constexpr uint32_t kWhatPing = 1;
constexpr uint32_t kWhatPong = 2;

class TestHandler final : public android::AHandler {
public:
    void onMessageReceived(const std::shared_ptr<android::AMessage>& msg) override {
        if (!msg) {
            return;
        }

        if (msg->what() == kWhatPing) {
            int32_t value = 0;
            msg->findInt32("value", &value);

            auto replyToken = msg->senderAwaitsResponse();
            auto reply = android::AMessage::obtain();
            reply->setWhat(kWhatPong);
            reply->setInt32("value", value + 1);
            reply->postReply(replyToken);
        }
    }
};

} // namespace

int main() {
    auto looper = android::ALooper::create();
    looper->setName("example_looper");

    auto handler = std::make_shared<TestHandler>();
    looper->registerHandler(handler);
    looper->start(false);

    std::thread client([handler]() {
        auto msg = android::AMessage::obtain(kWhatPing, handler);
        msg->setInt32("value", 41);

        std::shared_ptr<android::AMessage> response;
        android::status_t err = msg->postAndAwaitResponse(&response);
        if (err != android::OK || !response) {
            std::cout << "postAndAwaitResponse failed: " << err << '\n';
            return;
        }

        int32_t value = 0;
        response->findInt32("value", &value);
        std::cout << "response value: " << value << '\n';
    });

    client.join();
    looper->stop();

    return 0;
}
