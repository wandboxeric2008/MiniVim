#ifndef MINIVIM_TYPES_HPP
#define MINIVIM_TYPES_HPP

#include<cstddef>
#include<tuple>

namespace sjtu{
    //零基坐标，窗口保存显示列，编辑范围使用字节列
    struct Position{
        //正文行号
        size_t row_=0;
        //相对该行开头的列
        size_t column_=0;
    };
    //【ADV】按文本先后顺序比较两个坐标
    inline bool operator<(Position a,Position b){
        return std::tie(a.row_,a.column_)<std::tie(b.row_,b.column_);
    }
    //终端总尺寸，包含底部命令行
    struct ScreenSize{
        //总行数
        size_t rows_=0;
        //每行显示列数
        size_t columns_=0;
    };
    //当前窗口能显示的正文矩形
    struct Viewport{
        //最上方正文的行号
        size_t top_=0;
        //最左侧的显示列
        size_t left_=0;
        //正文高度
        size_t rows_=1;
        //正文宽度
        size_t columns_=1;
    };
    //编辑器分发按键时所处的模式
    enum class Mode{
        Normal,Insert,CommandLine,
        //【ADV】字符选区和整行选区
        Visual,VisualLine
    };
    //【ADV】前四项对应原有方向，后五项用于行内定位和指定行跳转
    enum class Motion{
        Left,Down,Up,Right,
        //【ADV】行首、首个非空格和行末
        LineStart,FirstNonBlank,LineEnd,
        //【ADV】分别处理gg和G
        FileStart,FileEnd
    };
}

#endif
