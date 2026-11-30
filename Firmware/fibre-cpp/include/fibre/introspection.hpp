#ifndef __FIBRE_INTROSPECTION_HPP
#define __FIBRE_INTROSPECTION_HPP

#include <stdlib.h>
#include <algorithm>
#include <cstring>

#pragma GCC push_options
#pragma GCC optimize ("s")

class TypeInfo;
class Introspectable;
using introspectable_storage_t = std::aligned_storage<4 * sizeof(uintptr_t), sizeof(uintptr_t)>::type;

struct PropertyInfo {
    const char * name; // 名称
    const TypeInfo* type_info; // 类型信息
};

/**
 * @brief Contains runtime accessible type information.
 * 
 * Specifically, this information consists of a list of PropertyInfo items which
 * enable accessing attributes of an object by a runtime string.
 * 
 * Typically, for each combination of C++ type and Fibre interface implemented
 * by this type, one (static constant) TypeInfo object will exist.
 */
class TypeInfo {
    friend class Introspectable;
public:
    // 初始化类型信息实例，property_table 表示属性表，property_table_length 表示属性表长度
    TypeInfo(const PropertyInfo* property_table, size_t property_table_length)
        : property_table_(property_table), property_table_length_(property_table_length) {}

    virtual introspectable_storage_t get_child(introspectable_storage_t obj, size_t idx) const = 0; // 按名称查找子项，obj 表示对象，idx 表示索引
    Introspectable get_child(const Introspectable& obj, const char * name, size_t length) const; // 按名称查找子项，obj 表示对象，name 表示名称，length 表示长度

protected:

    template<typename T> static T& as(Introspectable& obj); // 执行as，obj 表示对象
    template<typename T> static const T& as(const Introspectable& obj); // 执行as，obj 表示对象
    template<typename T> static Introspectable make_introspectable(T obj, const TypeInfo* type_info); // 创建支持自省，obj 表示对象，type_info 表示类型信息

private:
    const PropertyInfo* property_table_; // 属性表
    size_t property_table_length_; // 属性表长度
};

/**
 * @brief Wraps a reference to an application object by attaching runtime
 * accessible type information.
 * 
 * The reference that is wrapped is typically a pointer but can also be a small
 * temporary, on-demand constructed object such as a fibre::Property<...> which
 * contains multiple pointers.
 */
class Introspectable {
    friend class TypeInfo;
public:
    // 初始化支持自省实例
    Introspectable() {}

    /**
     * @brief Returns an Introspectable object for the attribute referenced by
     * the specified attribute name.
     * 
     * The name can consist of multiple parts separated by dots.
     * 
     * If the attribute does not exist, an invalid Introspectable is returned.
     * 
     * @param path: The name or path of the attribute.
     * @param length: The maximum length of the name.
     */
    // 按名称查找子项，path 表示对象或文件的访问路径，length 表示长度
    Introspectable get_child(const char * path, size_t length) {
        Introspectable current = *this; // 电流

        const char * begin = path; // 起点
        const char * end = std::find(begin, path + length, '\0'); // 结束

        while ((begin < end) && current.type_info_) {
            const char * end_of_token = std::find(begin, end, '.'); // 结束的令牌
            current = current.get_direct_child(begin, end_of_token - begin);
            begin = std::min(end, end_of_token + 1);
        }

        return current;
    };

    // 是否有效
    bool is_valid() {
        return type_info_;
    }

    // 获取类型信息
    const TypeInfo* get_type_info() {
        return type_info_;
    }

private:
    // 获取直接子项，name 表示名称，length 表示长度
    Introspectable get_direct_child(const char * name, size_t length) const {
        // 当前迭代的索引
        for (size_t i = 0; i < type_info_->property_table_length_; ++i) {
            if (!strncmp(name, type_info_->property_table_[i].name, length) && (length == strlen(type_info_->property_table_[i].name))) {
                Introspectable result; // 操作结果
                result.storage_ = type_info_->get_child(storage_, i);
                result.type_info_ = type_info_->property_table_[i].type_info;
                return result;
            }
        }
        return {};
    }

public: // these should technically be protected but are public for optimization reasons
    // We use this storage to hold generic small objects. Usually that's a pointer
    // but sometimes it's an on-demand constructed Property<...>.
    // Caution: only put objects in here which are trivially copyable, movable
    // and destructible as any custom operation wouldn't be called.
    introspectable_storage_t storage_; // 存储
    const TypeInfo* type_info_ = nullptr; // 类型信息
};

// 执行as，obj 表示对象
template<typename T> T& TypeInfo::as(Introspectable& obj) {
    static_assert(sizeof(T) <= sizeof(obj.storage_), "invalid size");
    return *(T*)&obj.storage_;
}
// 执行as，obj 表示对象
template<typename T> const T& TypeInfo::as(const Introspectable& obj) {
    static_assert(sizeof(T) <= sizeof(obj.storage_), "invalid size");
    return *(const T*)&obj.storage_;
}
// 创建支持自省，obj 表示对象，type_info 表示类型信息
template<typename T> Introspectable TypeInfo::make_introspectable(T obj, const TypeInfo* type_info) {
    Introspectable introspectable; // 支持自省
    as<T>(introspectable) = obj;
    introspectable.type_info_ = type_info;
    return introspectable;
}


template<typename T, bool = std::is_enum<T>::value> struct maybe_underlying_type; // maybe_underlying_type_t<T> resolves to the underlying type of T if T is an enum type or otherwise to T itself.
template<typename T> struct maybe_underlying_type<T, true> { typedef std::underlying_type_t<T> type; };
template<typename T> struct maybe_underlying_type<T, false> { typedef T type; };
template<typename T> using maybe_underlying_type_t = typename maybe_underlying_type<T>::type;


struct StringConvertibleTypeInfo {
    // 获取字符串，obj 表示对象，buffer 表示缓冲区，length 表示长度
    virtual bool get_string(const Introspectable& obj, char* buffer, size_t length) const { return false; }
    // 设置字符串，obj 表示对象，buffer 表示缓冲区，length 表示长度
    virtual bool set_string(const Introspectable& obj, char* buffer, size_t length) const { return false; }
};

struct FloatSettableTypeInfo {
    //virtual bool get_float(const Introspectable& obj, float* val) const { return false; }
    // 设置浮点数，obj 表示对象，val 表示数值
    virtual bool set_float(const Introspectable& obj, float val) const { return false; }
};

/* Built-in type infos ********************************************************/

template<typename T>
struct FibrePropertyTypeInfo;

// readonly property
template<typename T>
struct FibrePropertyTypeInfo<Property<const T>> : StringConvertibleTypeInfo, TypeInfo {
    using TypeInfo::TypeInfo;
    static const PropertyInfo property_table[]; // 属性表
    static const FibrePropertyTypeInfo<Property<const T>> singleton; // 单例

    // 按名称查找子项，obj 表示对象，idx 表示索引
    introspectable_storage_t get_child(introspectable_storage_t obj, size_t idx) const override {
        return {};
    }

    // 获取字符串，obj 表示对象，buffer 表示缓冲区，length 表示长度
    bool get_string(const Introspectable& obj, char* buffer, size_t length) const override {
        return to_string(static_cast<maybe_underlying_type_t<T>>(as<const Property<const T>>(obj).read()), buffer, length, 0);
    }
};

template<typename T>
const PropertyInfo FibrePropertyTypeInfo<Property<const T>>::property_table[] = {}; // 属性表
template<typename T>
const FibrePropertyTypeInfo<Property<const T>> FibrePropertyTypeInfo<Property<const T>>::singleton{FibrePropertyTypeInfo<Property<const T>>::property_table, sizeof(FibrePropertyTypeInfo<Property<const T>>::property_table) / sizeof(FibrePropertyTypeInfo<Property<const T>>::property_table[0])}; // 单例

// readwrite property
template<typename T>
struct FibrePropertyTypeInfo<Property<T>> : FloatSettableTypeInfo, StringConvertibleTypeInfo, TypeInfo {
    using TypeInfo::TypeInfo;
    static const PropertyInfo property_table[]; // 属性表
    static const FibrePropertyTypeInfo<Property<T>> singleton; // 单例
    // 创建支持自省，obj 表示对象
    static const Introspectable make_introspectable(Property<T> obj) { return TypeInfo::make_introspectable(obj, &singleton); }

    // 按名称查找子项，obj 表示对象，idx 表示索引
    introspectable_storage_t get_child(introspectable_storage_t obj, size_t idx) const override {
        return {};
    }

    // 获取字符串，obj 表示对象，buffer 表示缓冲区，length 表示长度
    bool get_string(const Introspectable& obj, char* buffer, size_t length) const override {
        return to_string(static_cast<maybe_underlying_type_t<T>>(as<const Property<T>>(obj).read()), buffer, length, 0);
    }

    // 设置字符串，obj 表示对象，buffer 表示缓冲区，length 表示长度
    bool set_string(const Introspectable& obj, char* buffer, size_t length) const override {
        maybe_underlying_type_t<T> value{}; // 值
        if (!from_string(buffer, length, &value, 0)) {
            return false;
        }
        as<const Property<T>>(obj).exchange(static_cast<T>(value));
        return true;
    }

    // 设置浮点数，obj 表示对象，val 表示数值
    bool set_float(const Introspectable& obj, float val) const override {
        maybe_underlying_type_t<T> value{}; // 值
        if (!conversion::set_from_float(val, &value)) {
            return false;
        }
        as<const Property<T>>(obj).exchange(static_cast<T>(value));
        return true;
    }
};

template<typename T>
const PropertyInfo FibrePropertyTypeInfo<Property<T>>::property_table[] = {}; // 属性表
template<typename T>
const FibrePropertyTypeInfo<Property<T>> FibrePropertyTypeInfo<Property<T>>::singleton{FibrePropertyTypeInfo<Property<T>>::property_table, sizeof(FibrePropertyTypeInfo<Property<T>>::property_table) / sizeof(FibrePropertyTypeInfo<Property<T>>::property_table[0])}; // 单例

#pragma GCC pop_options

#endif // __FIBRE_INTROSPECTION_HPP