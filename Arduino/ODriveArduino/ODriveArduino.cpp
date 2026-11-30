
#include "Arduino.h"
#include "ODriveArduino.h"

// Print with stream operator
// 将参数写入输出流并返回该流，obj 表示对象，arg 表示参数
template<class T> inline Print& operator <<(Print &obj,     T arg) { obj.print(arg);    return obj; }
// 将参数写入输出流并返回该流，obj 表示对象，arg 表示参数
template<>        inline Print& operator <<(Print &obj, float arg) { obj.print(arg, 4); return obj; }

// 绑定用于发送命令和接收应答的串口，serial 表示承载ODrive通信的串口流
ODriveArduino::ODriveArduino(Stream& serial)
    : serial_(serial) {}

// 设置目标位置
// 向指定轴发送位置指令，motor_number 表示接收指令的轴编号，position 表示位置
void ODriveArduino::SetPosition(int motor_number, float position) {
    SetPosition(motor_number, position, 0.0f, 0.0f);
}

// 向指定轴发送位置指令，motor_number 表示接收指令的轴编号，position 表示位置
// velocity_feedforward 表示速度前馈
void ODriveArduino::SetPosition(int motor_number, float position, float velocity_feedforward) {
    SetPosition(motor_number, position, velocity_feedforward, 0.0f);
}

// 向指定轴发送位置指令，motor_number 表示接收指令的轴编号，position 表示位置
// velocity_feedforward 表示速度前馈，current_feedforward 表示电流前馈
void ODriveArduino::SetPosition(int motor_number, float position, float velocity_feedforward, float current_feedforward) {
    serial_ << "p " << motor_number  << " " << position << " " << velocity_feedforward << " " << current_feedforward << "\n";
}

// 目标速度
// 向指定轴发送速度指令，motor_number 表示接收指令的轴编号，velocity 表示速度
void ODriveArduino::SetVelocity(int motor_number, float velocity) {
    SetVelocity(motor_number, velocity, 0.0f);
}

// 向指定轴发送速度指令，motor_number 表示接收指令的轴编号，velocity 表示速度
// current_feedforward 表示电流前馈
void ODriveArduino::SetVelocity(int motor_number, float velocity, float current_feedforward) {
    serial_ << "v " << motor_number  << " " << velocity << " " << current_feedforward << "\n";
}

// 向指定轴发送电流指令，motor_number 表示接收指令的轴编号，
void ODriveArduino::SetCurrent(int motor_number, float current) {
    serial_ << "c " << motor_number << " " << current << "\n";
}

// 向指定轴发送梯形轨迹的目标位置，motor_number 表示接收指令的轴编号，position 表示位置
void ODriveArduino::TrapezoidalMove(int motor_number, float position) {
    serial_ << "t " << motor_number << " " << position << "\n";
}

// 将串口应答转换为浮点数
float ODriveArduino::readFloat() {
    return readString().toFloat();
}

// 查询编码器估计的速度，motor_number 表示接收指令的轴编号
float ODriveArduino::GetVelocity(int motor_number) {
	serial_<< "r axis" << motor_number << ".encoder.vel_estimate\n";
	return ODriveArduino::readFloat();
}

// 查询编码器估计的位置，motor_number 表示接收指令的轴编号
float ODriveArduino::GetPosition(int motor_number) {
    serial_ << "r axis" << motor_number << ".encoder.pos_estimate\n";
    return ODriveArduino::readFloat();
}

// 将串口应答转换为整数
int32_t ODriveArduino::readInt() {
    return readString().toInt();
}

// 运行状态
// 请求切换轴状态，可选择等待轴返回空闲状态，axis 表示轴，requested_state 表示请求进入的状态
// wait_for_idle 表示是否等待轴回到空闲状态，timeout 表示超时
bool ODriveArduino::run_state(int axis, int requested_state, bool wait_for_idle, float timeout) {
    int timeout_ctr = (int)(timeout * 10.0f); // 剩余的轮询次数
    serial_ << "w axis" << axis << ".requested_state " << requested_state << '\n';
    if (wait_for_idle) {
        do {
            delay(100);
            serial_ << "r axis" << axis << ".current_state\n";
        } while (readInt() != AXIS_STATE_IDLE && --timeout_ctr > 0);
    }

    return timeout_ctr > 0;
}

// 从串口读取一行应答或等待超时
String ODriveArduino::readString() {
    String str = ""; // 接收的应答文本
    static const unsigned long timeout = 1000; // 超时
    unsigned long timeout_start = millis(); // 开始等待应答的时刻
    for (;;) {
        while (!serial_.available()) {
            if (millis() - timeout_start >= timeout) {
                return str;
            }
        }
        char c = serial_.read(); // 本次从串口读出的字符
        if (c == '\n')
            break;
        str += c;
    }
    return str;
}
