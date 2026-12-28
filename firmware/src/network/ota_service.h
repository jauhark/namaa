#pragma once

#include <functional>

class OtaService {
public:
    explicit OtaService(std::function<void()> onBeforeUpdate = nullptr,
                        std::function<void()> onActivityTick = nullptr);

    void begin();
    void update(bool networkReady);
    bool isReady() const;

private:
    std::function<void()> onBeforeUpdate_;
    std::function<void()> onActivityTick_;
    bool started_ = false;
};
