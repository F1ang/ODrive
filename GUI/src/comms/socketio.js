import io from 'socket.io-client';

// 套接字
let socket = undefined;
// 资源或服务的访问地址
let url = 'https://0.0.0.0:8080';

// 初始化套接字，url 表示资源或服务的访问地址
function initSocket(url) {
    socket = io(url);
}

// 设置URL，path 表示对象或文件的访问路径
export function setUrl(path) {
    if (socket) {
        socket.close();
        socket = undefined;
    }
    url = path;
    initSocket(url);
}

// 关闭套接字
export function closeSocket() {
    socket.close();
    socket = undefined;
}

// 添加事件监听器，event 表示事件
export function addEventListener(event) {
    if (!socket) {
        initSocket(url);
    }
    socket.on(event.type, event.callback);
}

// 发送事件，event 表示事件
export function sendEvent(event) {
    socket.emit(event.type, event.data);
}