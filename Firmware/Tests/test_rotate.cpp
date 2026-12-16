#include <doctest.h>

#include <algorithm>
#include <array>
#include <iostream>

// 验证数组轮转后首项引用随其位置更新
TEST_CASE("Rotate Axis State")
{
    std::array<int, 10> testArr = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9}; // 测试自动重装载值
    const int &currentVal = testArr.front(); // 电流数值
    CHECK(currentVal == testArr[0]);

    std::rotate(testArr.begin(), testArr.begin() + 1, testArr.end());
    CHECK(currentVal == testArr[0]);
    CHECK(currentVal == 1);

    CHECK(testArr.back() == 0);

    std::rotate(testArr.begin(), testArr.begin() + 1, testArr.end());
    CHECK(currentVal == testArr[0]);
    CHECK(currentVal == 2);
    CHECK(testArr.back() == 1);
}

// 验证填充操作覆盖数组中的全部元素
TEST_CASE("Fill Test")
{
    std::array<int, 10> testArr = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9}; // 测试自动重装载值
    std::fill(testArr.begin(), testArr.end(), 6);
    // 数值
    for (const auto &val : testArr) {
        CHECK(val == 6);
    }
}