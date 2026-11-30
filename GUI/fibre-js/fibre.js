
import wasm from './libfibre-wasm.js';

// 断言，expression 表示表达式
function assert(expression) {
    if (!expression) {
        throw Error("assert failed");
    }
}

// Fibre状态成功
const FIBRE_STATUS_OK = 0;
// Fibre状态已取消
const FIBRE_STATUS_CANCELLED = 1;
// Fibre状态已关闭
const FIBRE_STATUS_CLOSED = 2;
// Fibre状态无效参数
const FIBRE_STATUS_INVALID_ARGUMENT = 3;
// Fibre状态内部错误
const FIBRE_STATUS_INTERNAL_ERROR = 4;

// 指针大小
const ptrSize = 4;

// 获取错误，code 表示代码
function _getError(code) {
    if (code == FIBRE_CANCELLED) {
        return Error("libfibre: Operation Cancelled");
    } else if (code == FIBRE_STATUS_CLOSED) {
        return Error("libfibre: Closed");
    } else if (code == FIBRE_STATUS_INVALID_ARGUMENT) {
        return Error("libfibre: Invalid Argument");
    } else if (code == FIBRE_STATUS_INTERNAL_ERROR) {
        return Error("libfibre: Internal Error");
    } else {
        return Error("libfibre: Unknown Error " + code);
    }
}

class BasicCodec {
    // 构造函数，typeName 表示类型名称，byteLength 表示字节长度，littleEndian 表示小端字节序
    constructor(typeName, byteLength, littleEndian) {
        // 获取大小
        this.getSize = () => byteLength;
        // serialize 表示序列化，libfibre 表示与底层Fibre通信库交互的接口，val 表示数值
        this.serialize = (libfibre, val) => {
            // my缓冲区
            var myBuf = new ArrayBuffer(byteLength);
            new DataView(myBuf)['set' + typeName](0, val, littleEndian)
            return Array.from(new Uint8Array(myBuf));
        }
        // deserialize 表示反序列化，libfibre 表示与底层Fibre通信库交互的接口，buf 表示缓冲区
        this.deserialize = (libfibre, buf) => {
            // my缓冲区
            var myBuf = new ArrayBuffer(buf.length);
            new Uint8Array(myBuf).set(buf);
            return new DataView(myBuf)['get' + typeName](0, littleEndian);
        }
    }
}

// 编解码器
const codecs = {
    'int8': new BasicCodec('Int8', 1, true),
    'uint8': new BasicCodec('Uint8', 1, true),
    'int16': new BasicCodec('Int16', 2, true),
    'uint16': new BasicCodec('Uint16', 2, true),
    'int32': new BasicCodec('Int32', 4, true),
    'uint32': new BasicCodec('Uint32', 4, true),
    'int64': new BasicCodec('BigInt64', 8, true),
    'uint64': new BasicCodec('BigUint64', 8, true),
    'float': new BasicCodec('Float32', 4, true),
};

class EofError extends Error {
    // 构造函数，msg 表示报文
    constructor(msg) {
        super(msg);
    }
}

class TxStream {
    // 构造函数，libfibre 表示与底层Fibre通信库交互的接口，handle 表示句柄
    constructor(libfibre, handle) {
        // 与底层Fibre通信库交互的接口
        this._libfibre = libfibre;
        // 句柄
        this._handle = handle;
        // 是否已关闭
        this.isClosed = false;
        this._libfibre._txStreamMap[this._handle] = this;
    }

    // 写入，data 表示数据
    write(data) {
        assert(this._handle);
        // resolve 表示解析请求或完成异步操作，reject 表示拒绝
        return new Promise((resolve, reject) => {
            // 字节长度
            let byteLength = Array.isArray(data) ? data.length : data.byteLength;
            if (!Array.isArray(data)) {
                data = new Uint8Array(data.buffer, data.byteOffset, data.byteLength)
            }
            this._buf = [this._libfibre.wasm.malloc(byteLength), byteLength];
            this._libfibre.wasm.Module.HEAPU8.set(data, this._buf[0]);
            this._writeResolve = resolve;
            this._writeReject = reject;
            this._libfibre.wasm.Module._libfibre_start_tx(this._handle, this._buf[0], this._buf[1], this._libfibre._onTxCompleted, this._handle);
        });
    }

    // 写入全部，data 表示数据
    async writeAll(data) {
        while (true) {
            // n已写入
            const nWritten = await this.write(data);
            data = data.slice(nWritten);
            if (data.length == 0) {
                break;
            }
            if (this.isClosed) {
                throw EofError(`the TX stream was closed but there are still ${data.length} bytes left to send`);
            }
            assert(nWritten > 0); // ensure progress
        }
    }

    // 关闭，status 表示状态
    close(status) {
        assert(this._handle);
        this._libfibre.wasm.Module._libfibre_close_tx(this._handle, status);
        delete this._handle;
    }

    // 完成，status 表示状态，txEnd 表示发送结束
    _complete(status, txEnd) {
        // 长度
        const len = txEnd - this._buf[0];
        assert(len <= this._buf[1]);
        this._libfibre.wasm.free(this._buf[0]);
        delete this._buf;
        // 解析请求或完成异步操作
        const resolve = this._writeResolve;
        // 拒绝
        const reject = this._writeReject;
        delete this._writeResolve;
        delete this._writeReject;

        this.isClosed = this.isClosed || (status == FIBRE_STATUS_CLOSED);

        if (status == FIBRE_STATUS_OK || status == FIBRE_STATUS_CLOSED) {
            resolve(len);
        } else {
            reject(_getError(status));
        }
    }
}

class RxStream {
    // 构造函数，libfibre 表示与底层Fibre通信库交互的接口，handle 表示句柄
    constructor(libfibre, handle) {
        // 与底层Fibre通信库交互的接口
        this._libfibre = libfibre;
        // 句柄
        this._handle = handle;
        // 是否已关闭
        this.isClosed = false;
        this._libfibre._rxStreamMap[this._handle] = this;
    }

    // 读取，len 表示长度
    read(len) {
        assert(this._handle);
        // resolve 表示解析请求或完成异步操作，reject 表示拒绝
        return new Promise((resolve, reject) => {
            this._buf = [this._libfibre.wasm.malloc(len), len];
            this._readResolve = resolve;
            this._readReject = reject;
            this._libfibre.wasm.Module._libfibre_start_rx(this._handle, this._buf[0], this._buf[1], this._libfibre._onRxCompleted, this._handle);
        });
    }

    // 读取全部，len 表示长度
    async readAll(len) {
        // 数据
        let data = [];
        while (true) {
            // 数据块
            let chunk = await this.read(len - data.length);
            data.push(...chunk);
            if (data.length >= len) {
                break;
            }
            if (this.isClosed) {
                throw EofError(`the RX stream was closed but there are still ${len - data.length} bytes left to receive`);
            }
            assert(chunk.length > 0); // ensure progress
        }
        return data;
    }

    // 关闭，status 表示状态
    close(status) {
        assert(this._handle);
        this._libfibre.wasm.Module._libfibre_close_rx(this._handle, status);
        delete this._handle;
    }

    // 完成，status 表示状态，rxEnd 表示接收结束
    _complete(status, rxEnd) {
        // 长度
        const len = rxEnd - this._buf[0];
        assert(len <= this._buf[1]);
        // 操作结果
        const result = new Uint8Array(this._libfibre.wasm.Module.HEAPU8.buffer, this._buf[0], len).slice(0);
        this._libfibre.wasm.free(this._buf[0]);
        delete this._buf;
        // 解析请求或完成异步操作
        const resolve = this._readResolve;
        // 拒绝
        const reject = this._readReject;
        delete this._readResolve;
        delete this._readReject;

        this.isClosed = this.isClosed || (status == FIBRE_STATUS_CLOSED);

        if (status == FIBRE_STATUS_OK || status == FIBRE_STATUS_CLOSED) {
            resolve(result);
        } else {
            reject(_getError(status));
        }
    }
}

class RemoteInterface {
    // 构造函数，libfibre 表示与底层Fibre通信库交互的接口，intfName 表示接口名称
    constructor(libfibre, intfName) {
        // 与底层Fibre通信库交互的接口
        this._libfibre = libfibre;
        // 接口名称
        this.intfName = intfName;
        // _onLost 表示处理丢失，resolve 表示解析请求或完成异步操作
        this._onLost = new Promise((resolve) => this._onLostResolve = resolve);
    }
}

// 过期对象
const _staleObject = {};

class RemoteAttribute {
    // 构造函数，libfibre 表示与底层Fibre通信库交互的接口，handle 表示句柄，subintf 表示子接口
    // subintfName 表示子接口名称
    constructor(libfibre, handle, subintf, subintfName) {
        // 与底层Fibre通信库交互的接口
        this._libfibre = libfibre;
        // 句柄
        this._handle = handle;
        // 子接口
        this._subintf = subintf;
        // 子接口名称
        this._subintfName = subintfName;
    }

    // 获取，obj 表示对象
    get(obj) {
        // 对象句柄指针
        let objHandlePtr = this._libfibre.wasm.malloc(ptrSize);
        try {
            this._libfibre.wasm.Module._libfibre_get_attribute(obj._handle, this._handle, objHandlePtr);
            return this._libfibre._objMap[this._libfibre._derefIntPtr(objHandlePtr)];
        } finally {
            this._libfibre.wasm.free(objHandlePtr);
        }
    }
}

class RemoteFunction extends Function {
    // 构造函数，libfibre 表示与底层Fibre通信库交互的接口，handle 表示句柄，inputArgs 表示输入参数
    // outputArgs 表示输出参数
    constructor(libfibre, handle, inputArgs, outputArgs) {
        // 闭包，args 表示参数
        let closure = function(...args) { 
            return closure._call(this, ...args);
        }
        closure._libfibre = libfibre;
        closure._handle = handle;
        closure._inputArgs = inputArgs;
        closure._outputArgs = outputArgs;
        // Return closure instead of the original "this" object that was
        // associated with the constructor call.
        return Object.setPrototypeOf(closure, new.target.prototype);
    }
    
    /**
     * @brief Starts a function call on this function.
     * @return {TxStream, RxStream, Promise} A TX stream that can be used to
     * send data on this function call, an RX stream that can be used to receive
     * data on this function call and a promise that will be completed once the
     * function call completes.
     */
    // 启动调用，obj 表示对象
    startCall(obj) {
        // _callHandle 表示调用句柄，_txStreamHandle 表示发送数据流句柄
        // _rxStreamHandle 表示接收数据流句柄
        let _callHandle, _txStreamHandle, _rxStreamHandle;
        // completionPromise 表示完成异步结果，resolve 表示解析请求或完成异步操作，reject 表示拒绝
        let completionPromise = new Promise((resolve, reject) => {
            // 完成回调，status 表示状态
            let completer = (status) => {
                if (status == FIBRE_STATUS_OK) {
                    resolve();
                } else {
                    reject(_getError(status));
                }
            };
            [_callHandle, _txStreamHandle, _rxStreamHandle] = this._libfibre._withOutputArg(
                // _callHandlePtr 表示调用句柄指针，_txStreamHandlePtr 表示发送数据流句柄指针
                // _rxStreamHandlePtr 表示接收数据流句柄指针
                (_callHandlePtr, _txStreamHandlePtr, _rxStreamHandlePtr) =>
                    this._libfibre.wasm.Module._libfibre_start_call(obj._handle, this._handle,
                        _callHandlePtr,
                        _txStreamHandlePtr, _rxStreamHandlePtr, this._libfibre._onCallCompleted,
                        this._libfibre._allocRef(completer)));
        });
        return [
            new TxStream(this._libfibre, _txStreamHandle),
            new RxStream(this._libfibre, _rxStreamHandle),
            completionPromise];
    }

    // 调用，obj 表示对象，args 表示参数
    async _call(obj, ...args) {
        assert(args.length == this._inputArgs.length);

        // 发送缓冲区
        let txBuf = [];
        // 参数描述
        for (let argSpec of this._inputArgs) {
            txBuf.push(...argSpec.codec.serialize());
        }
        
        // rxLen 表示接收长度，a 表示已累计的输出字节数，b 表示正在计算编码长度的输出参数
        const rxLen = this._outputArgs.reduce((a, b) => a + b.codec.getSize(), 0);
        assert(Number.isInteger(rxLen));

        // txStream 表示发送数据流，rxStream 表示接收数据流，completionPromise 表示完成异步结果
        const [txStream, rxStream, completionPromise] = this.startCall(obj);

        // RX must be started before TX
        // 接收异步结果
        const rxPromise = rxStream.readAll(rxLen);
        await txStream.writeAll(txBuf);
        // 接收缓冲区
        let rxBuf = await rxPromise;
        await completionPromise;

        // 输出项
        let outputs = [];
        // 参数描述
        for (let argSpec of this._outputArgs) {
            // 参数长度
            let argLength = argSpec.codec.getSize()
            outputs.push(argSpec.codec.deserialize(self._libfibre, rxBuf.slice(0, argLength)))
            rxBuf = rxBuf.slice(argLength);
        }

        if (outputs.length == 1) {
            return outputs[0];
        } else if (outputs.length > 1) {
            return outputs;
        }
    }
}

class LibFibre {
    // 构造函数，wasm 表示提供底层通信函数的WebAssembly模块
    constructor(wasm) {
        // 提供底层通信函数的WebAssembly模块
        this.wasm = wasm;

        // The following functions are JavaScript callbacks that get invoked from C
        // code (WebAssembly). We convert each function to a pointer which can then
        // be passed to C code.
        // Function signature codes are documented here:
        // https://github.com/aheejin/emscripten/blob/master/site/source/docs/porting/connecting_cpp_and_javascript/Interacting-with-code.rst#calling-javascript-functions-as-function-pointers-from-c

        // _onPost 表示处理Post，cb 表示回调，cbCtx 表示回调上下文
        this._onPost = wasm.addFunction((cb, cbCtx) => {
            // TODO
            console.log("event loop post");
            // resolve 表示解析请求或完成异步操作，reject 表示拒绝
            return new Promise((resolve, reject) => {
                cb(cbCtx);
                resolve();
            });
        }, 'iii');

        // _onCallLater 表示处理调用延后，delay 表示延时，cb 表示回调，cbCtx 表示回调上下文
        this._onCallLater = wasm.addFunction((delay, cb, cbCtx) => {
            console.log("event loop call later");
            return setTimeout(() => cb(cbCtx), delay * 1000);
        }, 'ifii')

        // _onCancelTimer 表示处理取消定时器，timer 表示定时器
        this._onCancelTimer = wasm.addFunction((timer) => {
            return cancelTimeout(timer);
        }, 'ii')

        // _onConstructObject 表示处理构造对象，ctx 表示调用方传递的上下文，obj 表示对象，intf 表示接口
        // intfName 表示接口名称，intfNameLength 表示接口名称长度
        this._onConstructObject = wasm.addFunction((ctx, obj, intf, intfName, intfNameLength) => {
            // JavaScript接口
            let jsIntf = this._loadJsIntf(intf, this.wasm.UTF8ArrayToString(this.wasm.Module.HEAPU8, intfName, intfNameLength));
            this._objMap[obj] = new jsIntf(this, obj);
        }, 'viiiii')

        // _onDestroyObject 表示处理销毁对象，ctx 表示调用方传递的上下文，obj 表示对象
        this._onDestroyObject = wasm.addFunction((ctx, obj) => {
            // JavaScript对象
            let jsObj = this._objMap[obj];
            delete this._objMap[obj];
            delete jsObj._handle;
            Object.setPrototypeOf(jsObj, _staleObject);
            console.log("destroyed remote object");
            jsObj._oldHandle = obj;
            jsObj._onLostResolve();
        }, 'vii')

        // _onStartDiscovery 表示处理启动发现，ctx 表示调用方传递的上下文，discCtx 表示发现上下文
        // specs 表示描述，specsLength 表示描述长度
        this._onStartDiscovery = wasm.addFunction((ctx, discCtx, specs, specsLength) => {
            console.log("start discovery");
            // 发现器
            let discoverer = this._deref(ctx);
            discoverer.startChannelDiscovery(
                this.wasm.UTF8ArrayToString(this.wasm.Module.HEAPU8, specs, specsLength),
                discCtx);
        }, 'viiii')

        // _onStopDiscovery 表示处理停止发现，ctx 表示调用方传递的上下文，discCtx 表示发现上下文
        this._onStopDiscovery = wasm.addFunction((ctx, discCtx) => {
            console.log("stop discovery");
            this._freeRef(ctx);
        }, 'viiii')

        // _onFoundObject 表示处理已发现对象，ctx 表示调用方传递的上下文，obj 表示对象
        this._onFoundObject = wasm.addFunction((ctx, obj) => {
            // 处理已发现对象
            let onFoundObject = this._deref(ctx);
            onFoundObject(this._objMap[obj]);
        }, 'vii')

        // _onAttributeAdded 表示处理属性已添加，ctx 表示调用方传递的上下文，attr 表示属性，name 表示名称
        // nameNength 表示名称Nength，subintf 表示子接口，subintfName 表示子接口名称
        // subintfNameLength 表示子接口名称长度
        this._onAttributeAdded = wasm.addFunction((ctx, attr, name, nameNength, subintf, subintfName, subintfNameLength) => {
            // JavaScript接口
            let jsIntf = this._intfMap[ctx];
            // JavaScript属性
            let jsAttr = new RemoteAttribute(this, attr, subintf, this.wasm.UTF8ArrayToString(this.wasm.Module.HEAPU8, subintfName, subintfNameLength));
            Object.defineProperty(jsIntf.prototype, this.wasm.UTF8ArrayToString(this.wasm.Module.HEAPU8, name, nameNength), {
                // 获取
                get: function () { return jsAttr.get(this); }
            });
        }, 'viiiiiii')

        // _onAttributeRemoved 表示处理属性已移除，ctx 表示调用方传递的上下文，attr 表示属性
        this._onAttributeRemoved = wasm.addFunction((ctx, attr) => {
            console.log("attribute removed"); // TODO
        }, 'vii')

        // _onFunctionAdded 表示处理函数已添加，ctx 表示调用方传递的上下文，func 表示待调用的函数，name 表示名称
        // nameLength 表示名称长度，inputNames 表示输入名称列表，inputCodecs 表示输入编解码器
        // outputNames 表示输出名称列表，outputCodecs 表示输出编解码器
        this._onFunctionAdded = wasm.addFunction((ctx, func, name, nameLength, inputNames, inputCodecs, outputNames, outputCodecs) => {
            // JavaScript接口
            const jsIntf = this._intfMap[ctx];
            // JavaScript输入参数
            const jsInputParams = [...this._decodeArgList(inputNames, inputCodecs)];
            // JavaScript输出参数
            const jsOutputParams = [...this._decodeArgList(outputNames, outputCodecs)];
            // JavaScript函数
            let jsFunc = new RemoteFunction(this, func, jsInputParams, jsOutputParams);
            jsIntf.prototype[this.wasm.UTF8ArrayToString(this.wasm.Module.HEAPU8, name, nameLength)] = jsFunc;
        }, 'viiiiiiii')

        // _onFunctionRemoved 表示处理函数已移除，ctx 表示调用方传递的上下文，func 表示待调用的函数
        this._onFunctionRemoved = wasm.addFunction((ctx, func) => {
            console.log("function removed"); // TODO
        }, 'vii')

        // _onCallCompleted 表示处理调用已完成，ctx 表示调用方传递的上下文，status 表示状态
        this._onCallCompleted = wasm.addFunction((ctx, status) => {
            // 完成回调
            let completer = this._freeRef(ctx);
            completer(status);
        }, 'vii');

        // _onTxCompleted 表示处理发送已完成，ctx 表示调用方传递的上下文，txStream 表示发送数据流
        // status 表示状态，txEnd 表示发送结束
        this._onTxCompleted = wasm.addFunction((ctx, txStream, status, txEnd) => {
            this._txStreamMap[txStream]._complete(status, txEnd);
        }, 'viiii')

        // _onRxCompleted 表示处理接收已完成，ctx 表示调用方传递的上下文，rxStream 表示接收数据流
        // status 表示状态，rxEnd 表示接收结束
        this._onRxCompleted = wasm.addFunction((ctx, rxStream, status, rxEnd) => {
            this._rxStreamMap[rxStream]._complete(status, rxEnd);
        }, 'viiii')

        // 指针
        const ptr = this.wasm.Module._libfibre_get_version();
        // 版本数组
        const version_array = (new Uint16Array(wasm.Module.HEAPU8.buffer, ptr, 3))
        // 版本
        this.version = {
            major: version_array[0],
            minor: version_array[1],
            patch: version_array[2]
        };

        // 接口映射
        this._intfMap = {};
        // 参考映射
        this._refMap = {};
        // 对象映射
        this._objMap = {};
        // 发送数据流映射
        this._txStreamMap = {};
        // 接收数据流映射
        this._rxStreamMap = {};

        // 句柄
        this._handle = this.wasm.Module._libfibre_open(
            this._onPost,
            0,
            0,
            this._onCallLater,
            this._onCancelTimer,
            this._onConstructObject,
            this._onDestroyObject
        );

        // USB发现器
        this.usbDiscoverer = new WebUsbDiscoverer(this);

        // 缓冲区
        let buf = [this.wasm.malloc(4), 4];
        try {
            // 长度
            let len = this.wasm.stringToUTF8Array("usb", this.wasm.Module.HEAPU8, buf[0], buf[1]);
            this.wasm.Module._libfibre_register_discoverer(this._handle, buf[0], len,
                this._onStartDiscovery, this._onStopDiscovery, this._allocRef(this.usbDiscoverer));
        } finally {
            this.wasm.free(buf[0]);
        }
    }

    // 添加通道，mtu 表示最大传输单元，channelDiscoveryHandle 表示通道发现句柄
    addChannels(mtu, channelDiscoveryHandle) {
        console.log("add channel with mtu " + mtu);
        // txChannelId 表示发送通道标识符，rxChannelId 表示接收通道标识符
        // txChannelIdPtr 表示发送通道标识符指针，rxChannelIdPtr 表示接收通道标识符指针
        const [txChannelId, rxChannelId] = this._withOutputArg((txChannelIdPtr, rxChannelIdPtr) =>
            this.wasm.Module._libfibre_add_channels(this._handle, channelDiscoveryHandle, txChannelIdPtr, rxChannelIdPtr, mtu)
        );
        return [
            new RxStream(this, txChannelId),
            new TxStream(this, rxChannelId)
        ];
    }

    // 启动发现，filter 表示过滤条件，onFoundObject 表示处理已发现对象
    startDiscovery(filter, onFoundObject) {
        // 缓冲区
        let buf = [this.wasm.malloc(filter.length + 1), filter.length + 1];
        try {
            // 长度
            let len = this.wasm.stringToUTF8Array(filter, this.wasm.Module.HEAPU8, buf[0], buf[1]);
            // 发现句柄指针
            this._withOutputArg((discoveryHandlePtr) => 
                this.wasm.Module._libfibre_start_discovery(this._handle, buf[0], len,
                    discoveryHandlePtr,
                    this._onFoundObject, this._onStopped, this._allocRef(onFoundObject)));
        } finally {
            this.wasm.free(buf[0]);
        }
    }

    /**
     * @brief Allocates a unique integer key for the specified JavaScript object.
     * 
     * The unique key can later be used to look up the JavaScript object using
     * _freeRef().
     */
    // 分配参考，obj 表示对象
    _allocRef(obj) {
        // 标识符
        let id = 0;
        while (++id in this._refMap) {}
        console.log("allocating id " + id, obj);
        this._refMap[id] = obj;
        return id;
    }

    // 解引用，id 表示标识符
    _deref(id) {
        return this._refMap[id];
    }

    // 解引用Int指针，ptr 表示指针
    _derefIntPtr(ptr) {
        return new Uint32Array(this.wasm.Module.HEAPU8.buffer, ptr, 1)[0]
    }

    // 获取字符串列表，ptr 表示指针
    * _getStringList(ptr) {
        // 当前迭代的索引
        for (let i = 0; this._derefIntPtr(ptr + i * ptrSize); ++i) {
            yield this.wasm.UTF8ArrayToString(this.wasm.Module.HEAPU8, this._derefIntPtr(ptr + i * ptrSize));
        }
    }

    /**
     * @bried Deallocates a unique integer key that was previously obtained with
     * _allocRef.
     * 
     * @return The JavaScript object that was passed to the corresponding
     * _allocRef call.
     */
    // 空闲参考，id 表示标识符
    _freeRef(id) {
        // 对象
        let obj = this._refMap[id];
        delete this._refMap[id];
        console.log("freeing id " + id, obj);
        return obj;
    }

    // 使用输出参数，func 表示待调用的函数
    _withOutputArg(func) {
        // 指针列表
        let ptrs = [];
        try {
            // 当前迭代的索引
            for (let i = 0; i < func.length; ++i) {
                ptrs.push(this.wasm.malloc(ptrSize));
            }
            func(...ptrs);
            // 指针
            return ptrs.map((ptr) => this._derefIntPtr(ptr));
        } finally {
            // 指针
            for (let ptr of ptrs) {
                this.wasm.free(ptr);
            }
        }
    }

    // 解码参数列表，argNames 表示参数名称列表，codecNames 表示编解码器名称列表
    * _decodeArgList(argNames, codecNames) {
        argNames = [...this._getStringList(argNames)];
        codecNames = [...this._getStringList(codecNames)];
        assert(argNames.length == codecNames.length);
        // 当前迭代的索引
        for (let i in argNames) {
            yield {
                name: argNames[i],
                codecName: codecNames[i],
                codec: codecs[codecNames[i]]
            };
        }
    }

    // 加载JavaScript接口，intfHandle 表示接口句柄，intfName 表示接口名称
    _loadJsIntf(intfHandle, intfName) {
        if (intfHandle in this._intfMap) {
            return this._intfMap[intfHandle];
        } else {
            class RemoteObject extends RemoteInterface {
                // 构造函数，libfibre 表示与底层Fibre通信库交互的接口，handle 表示句柄
                constructor(libfibre, handle) {
                    super(libfibre, intfName);
                    // 句柄
                    this._handle = handle;
                }
            };
            // JavaScript接口
            let jsIntf = RemoteObject;
            this._intfMap[intfHandle] = jsIntf;
            this.wasm.Module._libfibre_subscribe_to_interface(intfHandle,
                this._onAttributeAdded,
                this._onAttributeRemoved,
                this._onFunctionAdded,
                this._onFunctionRemoved,
                intfHandle);
            return jsIntf;
        }
    }

}

// 加载并初始化Fibre通信库
export function fibreOpen() {
    // 解析请求或完成异步操作
    return new Promise(async (resolve) => {
        // 模块
        let Module = {
            preRun: [function() {Module.ENV.FIBRE_LOG = "4"}], // enable logging
            // 实例化WebAssembly，info 表示信息，receiveInstance 表示接收实例
            instantiateWasm: async (info, receiveInstance) => {
                // 是否Webpack
                const isWebpack = typeof __webpack_require__ === 'function';
                // WebAssembly路径
                const wasmPath = isWebpack ? (await import("!!file-loader!./libfibre-wasm.wasm")).default
                    : "./libfibre-wasm.wasm";
                // 响应
                const response = fetch(wasmPath, { credentials: 'same-origin' });
                // 操作结果
                const result = await WebAssembly.instantiateStreaming(response, info);
                receiveInstance(result['instance']);
                return {};
            }
        };
        
        Module = await wasm(Module);
        await Module.ready;
        wasm.addFunction = Module.addFunction;
        wasm.stringToUTF8Array = Module.stringToUTF8Array;
        wasm.UTF8ArrayToString = Module.UTF8ArrayToString;
        wasm.malloc = Module._malloc;
        wasm.free = Module._free;
        wasm.Module = Module;
        
        resolve(new LibFibre(wasm));
    });
}

class WebUsbDiscoverer {
    // 构造函数，libfibre 表示与底层Fibre通信库交互的接口
    constructor(libfibre) {
        // 与底层Fibre通信库交互的接口
        this._libfibre = libfibre;
        // 发现进程
        this._discoveryProcesses = [];

        if (navigator.usb.onconnect != null) {
            console.warn("There was already a subscriber for usb.onconnect.");
        }
        // 事件
        navigator.usb.onconnect = (event) => {
            // 发现
            for (let discovery of this._discoveryProcesses) {
                this._consider(event.device, discovery.filter, discovery.handle);
            }
        }
        navigator.usb.ondisconnect = () => console.log("disconnect");

        // 滤波键列表
        this._filterKeys = {
            'idVendor': 'vendorId',
            'idProduct': 'productId',
            'bInterfaceClass': 'classCode',
            'bInterfaceSubClass': 'subclassCode',
            'bInterfaceProtocol': 'protocolCode',
        };

        // 显示Dialog
        this.showDialog = async () => {
            // filters 表示过滤器，d 表示正在枚举的设备发现任务
            let filters = this._discoveryProcesses.map((d) => d.filter);
            // 设备
            let dev = await navigator.usb.requestDevice({filters: filters});
            // 发现
            for (let discovery of this._discoveryProcesses) {
                this._consider(dev, discovery.filter, discovery.handle);
            }
        };
    }

    // 启动通道发现，specs 表示描述，discoveryHandle 表示发现句柄
    async startChannelDiscovery(specs, discoveryHandle) {
        // 过滤条件
        let filter = {}
        // 条目
        for (let item of specs.split(',')) {
            filter[this._filterKeys[item.split('=')[0]]] = item.split('=')[1]
        }

        this._discoveryProcesses.push({
            filter: filter,
            handle: discoveryHandle
        });

        // 设备
        for (let dev of await navigator.usb.getDevices({filters: [filter]})) {
            this._consider(dev, filter, discoveryHandle);
        }
    }

    // 判断，device 表示设备，filter 表示过滤条件，channelDiscoveryHandle 表示通道发现句柄
    async _consider(device, filter, channelDiscoveryHandle) {
        if ((filter.vendorId != undefined) && (filter.vendorId != device.vendorId)) {
            return;
        }
        if ((filter.productId != undefined) && (filter.productId != device.productId)) {
            return;
        }

        // 配置
        for (let config of device.configurations) {
            if (device.configuration !== null && device.configuration.configurationValue != config.configurationValue) {
                continue; // A configuration was already set and it's different from this one
            }

            // 接口
            for (let intf of config.interfaces) {
                // 复用
                for (let alternate of intf.alternates) {
                    // 不匹配
                    const mismatch = ((filter.classCode != undefined) && (filter.classCode != alternate.interfaceClass))
                                  || ((filter.subclassCode != undefined) && (filter.subclassCode != alternate.interfaceSubclass))
                                  || ((filter.protocolCode != undefined) && (filter.protocolCode != alternate.interfaceProtocol));
                    if (mismatch) {
                        continue;
                    }

                    await device.open();
                    await device.selectConfiguration(config.configurationValue);
                    await device.claimInterface(intf.interfaceNumber);

                    // epOut 表示端点输出，epIn 表示端点In
                    let epOut = null, epIn = null;
                    // 端点
                    for (let ep of alternate.endpoints) {
                        if (ep.type == "bulk" && ep.direction == "in")
                            epIn = ep;
                        else if (ep.type == "bulk" && ep.direction == "out")
                            epOut = ep;
                    }

                    device.knownInEndpoints = device.knownInEndpoints || [];
                    device.knownOutEndpoints = device.knownOutEndpoints || [];
                    console.log(device.knownOutEndpoints);
                    if (device.knownInEndpoints.indexOf(epIn.endpointNumber) >= 0) {
                        continue;
                    }
                    if (device.knownOutEndpoints.indexOf(epOut.endpointNumber) >= 0) {
                        continue;
                    }
                    device.knownInEndpoints.push(epIn.endpointNumber);
                    device.knownOutEndpoints.push(epOut.endpointNumber);

                    // 最大传输单元
                    let mtu = Math.min(epIn.packetSize, epOut.packetSize);
                    // txChannel 表示发送通道，rxChannel 表示接收通道
                    const [txChannel, rxChannel] = this._libfibre.addChannels(mtu, channelDiscoveryHandle);
                    this._connectBulkInEp(device, epIn, rxChannel);
                    this._connectBulkOutEp(device, epOut, txChannel);
                }
            }
        }
    }

    // 连接批量传输输出端点，dev 表示设备，ep 表示端点，stream 表示数据流
    async _connectBulkOutEp(dev, ep, stream) {
        while (true) {
            //console.log("waiting for data from libfibre...");
            // 数据
            const data = await stream.read(ep.packetSize);
            //console.log("forwarding " + data.length + " bytes to USB...");
            //console.log(data);
            // 操作结果
            let result;
            try {
                result = await dev.transferOut(ep.endpointNumber, data);
            // 捕获的异常
            } catch (e) { // TODO: propagate actual transfer errors
                result = {status: "stall"};
            }
            assert(result.bytesWritten == data.length);
            console.log(dev.opened);
            if (!dev.opened || result.status == "stall") {
                stream.close(FIBRE_STATUS_CLOSED);
                break;
            }
            assert(result.status == "ok")
        };
    }

    // 连接批量传输In端点，dev 表示设备，ep 表示端点，stream 表示数据流
    async _connectBulkInEp(dev, ep, stream) {
        while (true) {
            //console.log("waiting for up to " + epIn.packetSize + " bytes from USB...");
            // 操作结果
            let result;
            try {
                result = await dev.transferIn(ep.endpointNumber, ep.packetSize);
            // 捕获的异常
            } catch (e) { // TODO: propagate actual transfer errors
                result = {status: "stall"};
            }
            //console.log("got for data from USB...");
            console.log(dev.opened);
            console.log(dev);
            if (!dev.opened || result.status == "stall") {
                stream.close(FIBRE_STATUS_CLOSED);
                break;
            }
            assert(result.status == "ok");
            //console.log("forwarding " + result.data.byteLength + " bytes to libfibre...");
            // 长度
            const len = await stream.write(result.data);
            assert(len == result.data.byteLength);
        }
    }
}
