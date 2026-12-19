#ifndef MINIVIM_HISTORY_HPP
#define MINIVIM_HISTORY_HPP

#include"Command.hpp"
#include<array>
#include<vector>

namespace sjtu{
    //【ADV】按字节保存标记，未设置或所在行被删时没有值
    using Marks=std::array<std::optional<Position>,26>;
    //【ADV】用于撤销的一侧正文，只长期保留发生变化的行
    struct Snapshot{
        //【ADV】修改前或修改后的连续行
        std::vector<std::string> lines;
        //【ADV】该时刻各标记的位置
        Marks marks;
        //【ADV】与保存节点比较的编号
        size_t version=0;
        //【ADV】最后一行是否写出换行
        bool newline=false;
    };
    //【ADV】记录一次整行增删，用于移动修改之后才设置的标记
    struct RowEdit{
        //【ADV】受影响的首行
        size_t row;
        //【ADV】从这里移除的行数
        size_t erased;
        //【ADV】在这里插入的行数
        size_t added;
    };
    //【ADV】同一次编辑撤销和重做时都使用编辑前确定的恢复位置
    struct Change{
        //【ADV】修改前的内容
        Snapshot before;
        //【ADV】修改后的内容
        Snapshot after;
        //【ADV】按发生顺序排列，撤销时倒序应用逆操作
        std::vector<RowEdit> edits;
        //【ADV】两侧公共前缀之后的第一行
        size_t row=0;
        //【ADV】恢复时还要在目标文本上钳制的坐标
        Position cursor;
    };
    //【ADV】单独保存U需要的那一行，连续恢复时交换内容
    struct SavedLine{
        //【ADV】目标行及保存的字节列
        Position cursor;
        //【ADV】首次编辑该行前的正文
        std::string text;
    };
    //【ADV】一次可视选择的形状，供带次数的选择和点命令重用
    struct Selection{
        //【ADV】选中的行数，零表示没有历史
        size_t rows=0;
        //【ADV】单行时为长度，多行时为末行选中长度
        size_t columns=0;
        //【ADV】是否整行选择
        bool line=false;
    };
    //【ADV】重复操作保留解析后的命令，插入和搜索还需要相应的输入
    struct Repeat{
        //【ADV】包含次数和指定寄存器的完整命令
        EditorAction action;
        //【ADV】有效的插入按键，省略退出键
        std::vector<KeyEvent> keys;
        //【ADV】可视修改时的范围形状
        Selection selection;
        //【ADV】带搜索操作的查找内容
        std::string pattern;
    };
}

#endif
