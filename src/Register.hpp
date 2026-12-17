#ifndef MINIVIM_REGISTER_HPP
#define MINIVIM_REGISTER_HPP

#include"Key.hpp"
#include<array>
#include<vector>
#include<string>

namespace sjtu{
    //【ADV】同一寄存器既能作为文本粘贴，也可以按原始按键回放
    struct Register{
        //【ADV】多行之间用换行分隔，整行复制另带末尾换行
        std::string text;
        //【ADV】粘贴时决定插入完整行还是字符
        bool line=false;
        //【ADV】录制宏时保留退格、删除等特殊按键
        std::vector<KeyEvent> keys;
    };
}

#endif
