#include "Window.hpp"
#include "TextLayout.hpp"

#include <algorithm>
#include <cctype>

namespace sjtu {

    constexpr std::size_t kInfinitColumn=-1;//【ADV】用来弄到行末

    //【ADV】本行第一个非空格的字符下标（tab不算空格），空行返回0，全空格行返回最后一个字符
    std::size_t FirstNoBlankIndex(const std::string& line){
        if(line.empty()){
            return 0;
        }
        for(size_t i=0;i+1<=line.size();i++){
            if(line[i]!=' '){
                return i;
            }
        }
        return (line.size()-1);
    }

    //【ADV】按字符下标放置光标的显示列位置。越界时放到该行最后一个字符。空行则到0
    void Window::SetCursorToIndex(const Buffer& buffer,size_t row,size_t index){
        row=std::min(std::max(buffer.GetLineCount(),(size_t)1)-1,row);
        const std::string& rowofbuffer=buffer.GetLineAt(row);
        index=std::min(std::max(rowofbuffer.size(),(size_t)1)-1,index);
        SetCursor(buffer,{row,index},false);
        return;
    }


void Window::Resize(ScreenSize terminal_size) {
    //底部留一行给命令或提示,其余作为正文区域;正文行数和列数都至少取1
    //修改视口即可
    //throw std::runtime_error("Not implemented.");
    if(terminal_size.columns_>=1){
        viewport_.columns_=terminal_size.columns_;
    }
    else{
        viewport_.columns_=1;
    }
    if(terminal_size.rows_>=2){
        viewport_.rows_=terminal_size.rows_-1;
    }
    else{
        viewport_.rows_=1;
    }
    return;
}

void Window::ApplyMotion(const Buffer& buffer, Motion motion,std::size_t count) {
    //1. 根据方向调用对应的移动函数,Basic中每次移动一步,在Advanced中你可以改变count/添加别的case
    //2. 将行列限制在Normal模式的合法范围内(Buffer应始终至少有一行)
    //3. 调整视口,让移动后的光标可见(EnsureCursorVisible)
    //throw std::runtime_error("Not implemented.");
    if(motion==Motion::Left){
        MoveLeft(buffer,count);
        return;
    }
    if(motion==Motion::Right){
        MoveRight(buffer,count);
        return;
    }
    if(motion==Motion::Up){
        MoveUp(buffer,count);
        return;
    }
    if(motion==Motion::Down){
        MoveDown(buffer,count);
        return;
    }
    if(motion==Motion::LineStart){
        cursor_.column_=0,desired_column_=0;
        EnsureCursorVisible(buffer);
        return;
    }
    if(motion==Motion::FirstNonBlank){
        MoveToLine(buffer,cursor_.row_);
        return;
    }
    if(motion==Motion::LineEnd){
        MoveToLine(buffer,cursor_.row_+count-1);
        const std::string& rowofbuffer=buffer.GetLineAt(cursor_.row_);
        if(!rowofbuffer.empty()){
            cursor_.column_=BufferColumnToRenderColumn(rowofbuffer,rowofbuffer.size()-1);
            EnsureCursorVisible(buffer);
        }
        desired_column_=kInfinitColumn;
        return;
    }
    if(motion==Motion::FileStart||motion==Motion::FileEnd){
        MoveToLine(buffer,count-1);
        return;
    }
    //motion非法
    return;
}

void Window::EnsureCursorVisible(const Buffer& buffer) {
    //1. 光标高于或低于可见区域时,调整top_,使光标刚好进入区域
    //2. 把光标的字符下标换算成显示列,再用相同思路调整left_
    //throw std::runtime_error("Not implemented.");
    if(cursor_.row_+1<=viewport_.top_){
        viewport_.top_=cursor_.row_;
    }
    else if(cursor_.row_>=viewport_.top_+viewport_.rows_){
        viewport_.top_=cursor_.row_+1-viewport_.rows_;
    }
    if(cursor_.column_+1<=viewport_.left_){
        viewport_.left_=cursor_.column_;
    }
    else if(cursor_.column_>=viewport_.left_+viewport_.columns_){
        viewport_.left_=cursor_.column_+1-viewport_.columns_;
    }
    return;
}

const Position& Window::GetCursor() const {
    //返回当前光标位置的只读引用
    //throw std::runtime_error("Not implemented.");
    return cursor_;
}

const Viewport& Window::GetViewport() const {
    //返回当前可见区域的只读引用,供Renderer绘制
    //throw std::runtime_error("Not implemented.");
    return viewport_;
}

void Window::SetCursor(const Buffer& buffer, Position position, bool allow_line_end) {
    //1. 先限制行号,再根据该行长度和allow_line_end限制列号
    //2. 用新位置更新上下移动时的目标显示列
    //3. 调整视口,保证光标可见
    //throw std::runtime_error("Not implemented.");
    unsigned long numberofrowsofbuffer{buffer.GetLineCount()};
    if(position.row_<numberofrowsofbuffer){
        cursor_.row_=position.row_;
    }
    else{
        if(numberofrowsofbuffer>=1){
            cursor_.row_=numberofrowsofbuffer-1;
        }
        else{
            cursor_.row_=0;
        }
    }
    unsigned long maxofcolumn{BufferColumnToRenderColumn(buffer.GetLineAt(cursor_.row_),buffer.GetLineAt(cursor_.row_).size())};
    if(maxofcolumn>=1){
        if(allow_line_end==false){
            maxofcolumn--;
        }
        if(position.column_<=maxofcolumn){
            cursor_.column_=BufferColumnToRenderColumn(buffer.GetLineAt(cursor_.row_),RenderColumnToBufferColumn(buffer.GetLineAt(cursor_.row_),position.column_));
        }
        else{
            cursor_.column_=maxofcolumn;
        }
    }
    else{
        cursor_.column_=0;
    }
    desired_column_=position.column_;
    EnsureCursorVisible(buffer);
    return;
}


void Window::MoveLeft(const Buffer& buffer, std::size_t count) {
    //向左移动count个字符,最多到行首,并更新目标显示列
    //throw std::runtime_error("Not implemented.");
    const std::string& rowofbuffer{buffer.GetLineAt(cursor_.row_)};
    if(rowofbuffer.empty()){
        return;
    }
    unsigned long currentbuffercolumn{RenderColumnToBufferColumn(rowofbuffer,cursor_.column_)};
    if(currentbuffercolumn<=0){
        return;
    }
    unsigned long newbuffercolumn=(currentbuffercolumn>count)?(currentbuffercolumn-count):0;
    cursor_.column_=BufferColumnToRenderColumn(rowofbuffer,newbuffercolumn);
    desired_column_=cursor_.column_;
    EnsureCursorVisible(buffer);
    return;
}

void Window::MoveRight(const Buffer& buffer, std::size_t count) {
    //向右移动count个字符,最多到最后一个字符,并更新目标显示列
    //throw std::runtime_error("Not implemented.");
    const std::string& rowofbuffer{buffer.GetLineAt(cursor_.row_)};
    if(rowofbuffer.empty()){
        return;
    }
    unsigned long currentbuffercolumn{RenderColumnToBufferColumn(rowofbuffer,cursor_.column_)};
    if(currentbuffercolumn>=rowofbuffer.size()-1){
        return;
    }
    unsigned long newbuffercolumn=std::min(currentbuffercolumn+count,rowofbuffer.size()-1);
    cursor_.column_=BufferColumnToRenderColumn(rowofbuffer,newbuffercolumn);
    desired_column_=cursor_.column_;
    EnsureCursorVisible(buffer);
    return;
}


void Window::MoveUp(const Buffer& buffer, std::size_t count) {
    //先算目标行,最多到第一行,再将期望的显示列换算成目标行的字符下标
    //经过短行时不要更新desired_screen_column_,这样继续移动到长行时能回到原来的列
    //throw std::runtime_error("Not implemented.");
    cursor_.row_=(cursor_.row_>count)?(cursor_.row_-count):0;
    ClampColumnToRow(buffer);
    EnsureCursorVisible(buffer);
    return;
}

void Window::MoveDown(const Buffer& buffer, std::size_t count) {
    //先算目标行,最多到最后一行,再根据desired_screen_column_寻找目标字符
    //与向上移动一样,保留期望显示列
    //throw std::runtime_error("Not implemented.");
    if(buffer.GetLineCount()==0){
        return;
    }
    cursor_.row_=std::min(cursor_.row_+count,buffer.GetLineCount()-1);
    ClampColumnToRow(buffer);
    EnsureCursorVisible(buffer);
    return;
}

void Window::ClampColumnToRow(const Buffer& buffer){
    const std::string& rowofbuffer=buffer.GetLineAt(cursor_.row_);
    if(rowofbuffer.empty()){
        cursor_.column_=0;
        return;
    }
    cursor_.column_=std::min(desired_column_,BufferColumnToRenderColumn(rowofbuffer,rowofbuffer.size()-1));
    return;
}


//【ADV】返回cursor_.column_对应的字符下标
size_t Window::CursorIndex(const Buffer& buffer) const{
    return RenderColumnToBufferColumn(buffer.GetLineAt(cursor_.row_),cursor_.column_);
}

//【ADV】
void Window::MoveToLine(const Buffer& buffer,std::size_t row){
    if(buffer.GetLineCount()==0){
        return;
    }
    if(row>buffer.GetLineCount()-1){
        row=buffer.GetLineCount()-1;
    }
    cursor_.row_=row;
    const std::string& rowofbuffer=buffer.GetLineAt(row);
    cursor_.column_=BufferColumnToRenderColumn(rowofbuffer,FirstNoBlankIndex(rowofbuffer));
    desired_column_=cursor_.column_;
    EnsureCursorVisible(buffer);
    return;
}

} // namespace sjtu
