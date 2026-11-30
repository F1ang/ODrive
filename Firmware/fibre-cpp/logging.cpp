
#include "logging.hpp"

#if !defined(_WIN32) && !defined(_WIN64) && !defined(__linux__) && !defined(__APPLE__) && !defined(EMSCRIPTEN)

namespace std {
StdoutStream cerr; // 输出诊断信息的数据流
}

#endif

namespace fibre {

Logger logger{}; // 日志记录器

// 获取日志记录器
Logger* get_logger() {
    return &logger;
}

}
