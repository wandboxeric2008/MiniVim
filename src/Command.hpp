#ifndef MINIVIM_COMMAND_HPP
#define MINIVIM_COMMAND_HPP

#include"Key.hpp"
#include"Types.hpp"
#include<optional>
#include<string>

namespace sjtu{
    //【ADV】区分尚未收齐的按键、移动、插入和需要结合其他参数执行的命令
    enum class ActionKind{
        None,Move,InsertBefore,InsertAfter,EnterCommandLine,Command
    };
    //【ADV】收齐一条命令后交给编辑器，操作符和移动的次数在此时已经合并
    struct EditorAction{
        //尚未收齐时不执行任何操作
        ActionKind kind_=ActionKind::None;
        //窗口可以直接处理的移动方向
        std::optional<Motion> motion_;
        //【ADV】两侧次数相乘后的有效次数
        size_t count_=1;
        //【ADV】替换字符、标记名或宏名
        char argument_=0;
        //【ADV】实际执行的键，双键命令取第二个键
        char key_=0;
        //【ADV】区分gg、ge、文本对象和窗口命令
        char prefix_=0;
        //【ADV】等待移动来确定范围的操作符
        char op_=0;
        //【ADV】指定的寄存器，零表示未命名寄存器
        char reg_=0;
        //【ADV】区分G与1G以及两种百分号命令
        bool counted_=false;
    };
    //【ADV】把普通模式和可视模式的按键逐个合并，取消命令时同时丢弃所有前缀
    class NormalModeParser{
        public:
            //【ADV】普通模式下接收一个按键
            EditorAction Feed(KeyEvent key);
            //【ADV】可视模式的操作符可以立即作用于选区
            EditorAction Feed(KeyEvent key,bool visual);
            //【ADV】判断此时按q是否可以结束录制
            bool Idle() const;
        private:
            //【ADV】尚待补全的命令
            EditorAction action_;
            //【ADV】当前一侧已经读到的十进制数
            size_t count_=0;
            //【ADV】等待第二个按键的前缀
            char pending_=0;
    };
}

#endif
