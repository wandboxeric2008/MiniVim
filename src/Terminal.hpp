#ifndef MINIVIM_TERMINAL_HPP
#define MINIVIM_TERMINAL_HPP

#include"Key.hpp"
#include"Types.hpp"
#include<optional>
#include<string_view>
#include<termios.h>

namespace sjtu{
    //独占终端设置，构造时切换到逐字节输入，析构时恢复
    class Terminal{
        public:
            //保存原设置并关闭回显、行缓冲和自动转换
            Terminal();
            //正常退出和异常退出都尝试恢复原设置
            ~Terminal() noexcept;
            //禁止复制，避免同一份终端设置被恢复两次
            Terminal(const Terminal&)=delete;
            //禁止复制赋值，以免覆盖尚未恢复的设置
            Terminal& operator=(const Terminal&)=delete;
            //禁止转移终端管理职责
            Terminal(Terminal&&)=delete;
            //禁止移动赋值，保证原设置在析构前始终有效
            Terminal& operator=(Terminal&&)=delete;
            //读取一个按键，解析回车、退格和多字节转义序列
            KeyEvent ReadKey();
            //优先查询窗口尺寸，失败时借助光标位置测量
            ScreenSize GetScreenSize();
            //持续写入，直到整帧都传给终端
            void WriteOutput(std::string_view output);
            //清屏并把光标移回左上角
            void ClearScreen();
        private:
            //阻塞等待下一个字节，超时后继续读取
            char ReadByte();
            //短暂等待转义序列的后续字节，超时返回空值
            std::optional<char> TryReadByte();
            //请求终端报告光标行列，作为获取尺寸的备用方法
            ScreenSize QueryCursorPosition();
            //进入逐字节模式前的原始终端设置
            termios original_{};
    };
}

#endif
