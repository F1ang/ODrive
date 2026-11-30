
#include <fibre/channel_discoverer.hpp>
#include <string.h>
#include <stdio.h>
#include <algorithm>

using namespace fibre;

// 尝试解析键，begin 表示起点，end 表示结束，key 表示键，val_begin 表示值文本的起始位置
// val_end 表示值文本的尾后位置
bool ChannelDiscoverer::try_parse_key(const char* begin, const char* end, const char* key, const char** val_begin, const char** val_end) {
    ssize_t keylen = strlen(key); // 键长度

    while (begin != end) {
        const char* next_delim = std::find(begin, end, ','); // 下一项分隔符
        
        if ((next_delim - begin >= keylen) && (memcmp(begin, key, keylen) == 0)) {
            if (next_delim - begin == keylen) {
                // The key exists but has no value
                *val_begin = *val_end = next_delim;
                return true;
            } else if (begin[keylen] == '=') {
                *val_begin = begin + keylen + 1;
                *val_end = next_delim;
                return true;
            }
        }

        begin = std::min(next_delim + 1, end);
    }

    return false; // key not found
}

// 尝试解析键，begin 表示起点，end 表示结束，key 表示键，val 表示数值
bool ChannelDiscoverer::try_parse_key(const char* begin, const char* end, const char* key, int* val) {
    const char* val_begin; // 值文本的起始位置
    const char* val_end; // 值文本的尾后位置
    if (!try_parse_key(begin, end, key, &val_begin, &val_end)) {
        return false;
    }

    // Copy value to a null-terminated buffer
    char buf[val_end - val_begin + 1]; // 缓冲区
    memcpy(buf, val_begin, val_end - val_begin);
    buf[val_end - val_begin] = 0;

    return sscanf(buf, "0x%x", val) == 1
        || sscanf(buf, "%d", val) == 1;
}
