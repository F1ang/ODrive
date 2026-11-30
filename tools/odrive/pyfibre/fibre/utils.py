
import sys
import time
import threading
import platform
import subprocess
import os

try:
    if platform.system() == 'Windows':
        import win32console
        # TODO: we should win32console anyway so we could just omit colorama
        import colorama
        colorama.init()
except ImportError:
    print("Could not init terminal features.")
    sys.stdout.flush()
    pass
    
if sys.version_info < (3, 3):
    class TimeoutError(Exception):
        pass
else:
    # 超时错误
    TimeoutError = TimeoutError

## Threading utils ##
class Event():
    """
    Alternative to threading.Event(), enhanced by the subscribe() function
    that the original fails to provide.
    @param Trigger: if supplied, the newly created event will be triggered
                    as soon as the trigger event becomes set
    """
    # 初始化实例，trigger 表示通过端点调用设备上的无参数函数
    def __init__(self, trigger=None):
        # 事件
        self._evt = threading.Event()
        # 订阅者
        self._subscribers = []
        # 互斥锁
        self._mutex = threading.Lock()
        if not trigger is None:
            trigger.subscribe(lambda: self.set())

    # 是否设置
    def is_set(self):
        return self._evt.is_set()

    # 设置
    def set(self):
        """
        Sets the event and invokes all subscribers if the event was
        not already set
        """
        # 订阅者
        subscribers = []
        self._mutex.acquire()
        try:
            if not self._evt.is_set():
                self._evt.set()
                for s in self._subscribers:
                    subscribers.append(s)
        finally:
            self._mutex.release()

        # Invoke subscribes with the mutex released to prevent deadlocks
        # 要通知的订阅者
        for s in subscribers:
            s()

    # 订阅，handler 表示处理函数
    def subscribe(self, handler):
        """
        Invokes the specified handler exactly once as soon as the
        specified event is set. If the event is already set, the
        handler is invoked immediately.
        The subscribers are called in the reverse order in which they subscribed.
        Returns a function that can be invoked to unsubscribe.
        """
        if handler is None:
            raise TypeError
        self._mutex.acquire()
        try:
            self._subscribers.insert(0, handler)
            if self._evt.is_set():
                handler()
        finally:
            self._mutex.release()
        return handler
    
    # 取消订阅，handler 表示处理函数
    def unsubscribe(self, handler):
        self._mutex.acquire()
        try:
            self._subscribers.pop(self._subscribers.index(handler))
        finally:
            self._mutex.release()

    # 等待，timeout 表示超时
    def wait(self, timeout=None):
        if not self._evt.wait(timeout=timeout):
            raise TimeoutError()

    # 触发之后，timeout 表示超时
    def trigger_after(self, timeout):
        """
        Triggers the event after the specified timeout.
        This function returns immediately.
        """
        # 延迟执行触发
        def delayed_trigger():
            if not self.wait(timeout=timeout):
                self.set()
        threading.Thread(target=delayed_trigger)
        t.daemon = True
        t.start()
        

# 等待任一，timeout 表示超时，events 表示事件
def wait_any(timeout=None, *events):
    """
    Blocks until any of the specified events are triggered.
    Returns the index of the event that was triggerd or raises
    a TimeoutError
    Param timeout: A timeout in seconds
    """
    # or事件
    or_event = threading.Event()
    # 订阅列表
    subscriptions = []
    # 事件
    for event in events:
        subscriptions.append((event, event.subscribe(lambda: or_event.set())))
    or_event.wait(timeout=timeout)
    # 子项
    for event, sub in subscriptions:
        event.unsubscribe(sub)
    # 当前迭代的索引
    for i in range(len(events)):
        if events[i].is_set():
            return i
    raise TimeoutError()


## Log utils ##

class Logger():
    """
    Logs messages to stdout
    """

    # 颜色默认
    COLOR_DEFAULT = 0
    # 颜色绿色
    COLOR_GREEN = 1
    # 颜色青色
    COLOR_CYAN = 2
    # 颜色黄色
    COLOR_YELLOW = 3
    # 颜色红色
    COLOR_RED = 4

    # VT100颜色
    _VT100Colors = {
        COLOR_GREEN: '\x1b[92;1m',
        COLOR_CYAN: '\x1b[96;1m',
        COLOR_YELLOW: '\x1b[93;1m',
        COLOR_RED: '\x1b[91;1m',
        COLOR_DEFAULT: '\x1b[0m'
    }

    # 窗口32颜色
    _Win32Colors = {
        COLOR_GREEN: 0x0A,
        COLOR_CYAN: 0x0B,
        COLOR_YELLOW: 0x0E,
        COLOR_RED: 0x0C,
        COLOR_DEFAULT: 0x07
    }

    # 初始化实例，verbose 表示详细输出
    def __init__(self, verbose=True):
        # 前缀
        self._prefix = ''
        # 跳过底部行
        self._skip_bottom_line = False # If true, messages are printed one line above the cursor
        # 详细输出
        self._verbose = verbose
        # 打印锁
        self._print_lock = threading.Lock()
        if platform.system() == 'Windows':
            # 标准输出缓冲区
            self._stdout_buf = win32console.GetStdHandle(win32console.STD_OUTPUT_HANDLE)

    # 缩进，prefix 表示前缀
    def indent(self, prefix='  '):
        # 缩进后日志记录器
        indented_logger = Logger()
        indented_logger._prefix = self._prefix + prefix
        return indented_logger

    # 打印处理第二项上次行，text 表示文本，color 表示颜色
    def print_on_second_last_line(self, text, color):
        """
        Prints a text on the second last line.
        This can be used to print a message above the command
        prompt. If the command prompt spans multiple lines
        there will be glitches.
        If the printed text spans multiple lines there will also
        be glitches (though this could be fixed).
        """

        if platform.system() == 'Windows':
            # Windows <10 doesn't understand VT100 escape codes and the colorama
            # also doesn't support the specific escape codes we need so we use the
            # native Win32 API.
            # 信息
            info = self._stdout_buf.GetConsoleScreenBufferInfo()
            # 游标位置
            cursor_pos = info['CursorPosition']
            # 滚动矩形
            scroll_rect=win32console.PySMALL_RECTType(
                Left=0, Top=1,
                Right=info['Window'].Right,
                Bottom=cursor_pos.Y-1)
            # 滚动目标
            scroll_dest = win32console.PyCOORDType(scroll_rect.Left, scroll_rect.Top-1)
            self._stdout_buf.ScrollConsoleScreenBuffer(
                scroll_rect, scroll_rect, scroll_dest, # clipping rect is same as scroll rect
                u' ', Logger._Win32Colors[color]) # fill with empty cells with the desired color attributes
            # 行启动
            line_start = win32console.PyCOORDType(0, cursor_pos.Y-1)
            self._stdout_buf.WriteConsoleOutputCharacter(text, line_start)

        else:
            # Assume we're in a terminal that interprets VT100 escape codes.
            # TODO: test on macOS

            # Escape character sequence:
            #   ESC 7: store cursor position
            #   ESC 1A: move cursor up by one
            #   ESC 1S: scroll entire viewport by one
            #   ESC 1L: insert 1 line at cursor position
            #   (print text)
            #   ESC 8: restore old cursor position

            self._print_lock.acquire()
            sys.stdout.write('\x1b7\x1b[1A\x1b[1S\x1b[1L')
            sys.stdout.write(Logger._VT100Colors[color] + text + Logger._VT100Colors[Logger.COLOR_DEFAULT])
            sys.stdout.write('\x1b8')
            sys.stdout.flush()
            self._print_lock.release()

    # 打印带颜色，text 表示文本，color 表示颜色
    def print_colored(self, text, color):
        if self._skip_bottom_line:
            self.print_on_second_last_line(text, color)
        else:
            # On Windows, colorama does the job of interpreting the VT100 escape sequences
            self._print_lock.acquire()
            sys.stdout.write(Logger._VT100Colors[color] + text + Logger._VT100Colors[Logger.COLOR_DEFAULT] + '\n')
            sys.stdout.flush()
            self._print_lock.release()

    # 调试，text 表示文本
    def debug(self, text):
        if self._verbose:
            self.print_colored(self._prefix + text, Logger.COLOR_DEFAULT)
    # 操作是否成功，text 表示文本
    def success(self, text):
        self.print_colored(self._prefix + text, Logger.COLOR_GREEN)
    # 信息，text 表示文本
    def info(self, text):
        self.print_colored(self._prefix + text, Logger.COLOR_DEFAULT)
    # 通知，text 表示文本
    def notify(self, text):
        self.print_colored(self._prefix + text, Logger.COLOR_CYAN)
    # 警告，text 表示文本
    def warn(self, text):
        self.print_colored(self._prefix + text, Logger.COLOR_YELLOW)
    # 错误，text 表示文本
    def error(self, text):
        # TODO: write to stderr
        self.print_colored(self._prefix + text, Logger.COLOR_RED)
