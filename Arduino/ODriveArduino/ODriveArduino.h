
#ifndef ODriveArduino_h
#define ODriveArduino_h

#include "Arduino.h"
#include "ODriveEnums.h"

class ODriveArduino {
public:
    ODriveArduino(Stream& serial); // 绑定用于发送命令和接收应答的串口，serial 表示承载ODrive通信的串口流

    // Commands
    void SetPosition(int motor_number, float position); // 向指定轴发送位置指令，motor_number 表示接收指令的轴编号，position 表示位置
    // 向指定轴发送位置指令，motor_number 表示接收指令的轴编号，position 表示位置
    // velocity_feedforward 表示速度前馈
    void SetPosition(int motor_number, float position, float velocity_feedforward);
    // 向指定轴发送位置指令，motor_number 表示接收指令的轴编号，position 表示位置
    // velocity_feedforward 表示速度前馈，current_feedforward 表示电流前馈
    void SetPosition(int motor_number, float position, float velocity_feedforward, float current_feedforward);
    void SetVelocity(int motor_number, float velocity); // 向指定轴发送速度指令，motor_number 表示接收指令的轴编号，velocity 表示速度
    // 向指定轴发送速度指令，motor_number 表示接收指令的轴编号，velocity 表示速度
    // current_feedforward 表示电流前馈
    void SetVelocity(int motor_number, float velocity, float current_feedforward);
    void SetCurrent(int motor_number, float current); // 向指定轴发送电流指令，motor_number 表示接收指令的轴编号，
    void TrapezoidalMove(int motor_number, float position); // 向指定轴发送梯形轨迹的目标位置，motor_number 表示接收指令的轴编号，position 表示位置
    // Getters
    float GetVelocity(int motor_number); // 查询编码器估计的速度，motor_number 表示接收指令的轴编号
    float GetPosition(int motor_number); // 查询编码器估计的位置，motor_number 表示接收指令的轴编号
    // General params
    float readFloat(); // 将串口应答转换为浮点数
    int32_t readInt(); // 将串口应答转换为整数

    // State helper
    // 请求切换轴状态，可选择等待轴返回空闲状态，axis 表示轴，requested_state 表示请求进入的状态
    // wait_for_idle 表示是否等待轴回到空闲状态，timeout 表示超时
    bool run_state(int axis, int requested_state, bool wait_for_idle, float timeout = 10.0f);
private:
    String readString(); // 从串口读取一行应答或等待超时

    Stream& serial_; // 构造时绑定的通信串口
};

#endif //ODriveArduino_h
