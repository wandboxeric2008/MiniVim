#ifndef MINIVIM_MOTION_HPP
#define MINIVIM_MOTION_HPP

#include"Types.hpp"
#include<string_view>
#include<string>

namespace sjtu{
    //【ADV】按前导反斜杠的奇偶性判断引号或括号是否被转义
    bool Escaped(const std::string& line,size_t col);
    //【ADV】字符范围左闭右开，整行范围则使用首末两个行号，均包含在内
    struct Range{
        //【ADV】较早的位置
        Position first;
        //【ADV】字符范围的结束插入点或最后一行
        Position last;
        //【ADV】是否按整行操作
        bool line=false;
    };
    //【ADV】判断按键是否属于给定的命令集合
    inline bool In(char key,std::string_view keys){
        return keys.find(key)!=std::string_view::npos;
    }
    //【ADV】按小单词或大单词规则把字符分为空白、标识符和标点
    inline int WordType(char ch,bool big){
        if(In(ch," \t\n")){
            return 0;
        }
        return big||ch=='_'||(ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')?1:2;
    }
}

#endif
