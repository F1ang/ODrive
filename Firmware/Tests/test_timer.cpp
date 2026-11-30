#include <doctest.h>
#include "MotorControl/timer.hpp"
#include <stdint.h>

// 验证不同数值类型下计时器启动、停止和复位后的超时判断
TEST_CASE_TEMPLATE("Timer2", T, float, int, char, uint32_t){
    // 被测计时器
    Timer<T> myTimer;
    myTimer.setTimeout(10);
    myTimer.setIncrement(1);
    CHECK(!myTimer.expired());

    myTimer.start();
    CHECK(!myTimer.expired());
    // 模拟的更新次数
    for(int i = 0; i < 9; ++i){
        myTimer.update();
        CHECK(!myTimer.expired());
    }

    myTimer.update();
    CHECK(myTimer.expired());

    myTimer.stop();
    CHECK(myTimer.expired());
    
    myTimer.start();
    CHECK(myTimer.expired());

    myTimer.reset();
    CHECK(!myTimer.expired());
}