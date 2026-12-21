#include"Renderer.hpp"
#include"TextLayout.hpp"
#include<algorithm>

namespace sjtu{
    //【ADV】计算行号文字，同时显示两种行号时当前行左对齐
    std::string Number(size_t row,size_t cursor,const RenderState& state){
        if(!state.width_){
            return "";
        }
        //【ADV】到当前行的距离
        size_t distance=std::max(row,cursor)-std::min(row,cursor);
        //【ADV】本行是否用绝对行号
        bool absolute=state.number_&&(!state.relative_||row==cursor);
        //【ADV】不含空格的行号
        std::string label=std::to_string(absolute?row+1:distance);
        label.resize(std::min(label.size(),state.width_-1));
        //【ADV】预留一格分隔正文
        std::string pad(state.width_-1-label.size(),' ');
        //【ADV】讲义规定当前行用黄色，其余行用棕色，行号结束后立刻恢复正文颜色
        std::string color=row==cursor?"\x1b[38;2;255;255;0m":"\x1b[38;2;165;42;42m";
        return color+(absolute&&state.relative_?label+pad:pad+label)+"\x1b[0m ";
    }
    //【ADV】逐字符展开制表符，进入和离开选区时显式交换前景色与背景色
    std::string Display(const std::string& line,size_t row,const Viewport& view,const RenderState& state){
        //【ADV】已裁剪的可见文字及颜色序列
        std::string result;
        //【ADV】当前是否使用选区颜色
        bool active=false;
        //【ADV】当前字符在整行中的显示列
        size_t column=0;
        //【ADV】额外检查行末空白格
        for(size_t i=0;i<=line.size()&&column<view.left_+view.columns_;i++){
            //【ADV】选择范围以字节位置比较
            Position pos{row,i};
            //【ADV】没有选区时不输出颜色
            const auto& range=state.range_;
            //【ADV】当前字符是否处在选区
            bool selected=range&&(range->line?(range->first.row_<=row&&row<=range->last.row_):
                (!(pos<range->first)&&pos<range->last));
            if(i==line.size()&&(!selected||(!line.empty()&&range->line))){
                break;
            }
            //【ADV】行末的换行位置用空白格表示
            char ch=i<line.size()?line[i]:' ';
            //【ADV】下一个字符的起始显示列
            size_t next=NextScreenColumn(column,ch);
            if(next>view.left_){
                if(active!=selected){
                    //【ADV】交换课程终端的默认前景色和背景色，调色板编号与实际颜色的采样结果不同
                    result+=selected?"\x1b[38;2;0;0;0;48;2;240;240;240m":"\x1b[0m";
                    active=selected;
                }
                //【ADV】实际可见的列数
                size_t width=std::min(next,view.left_+view.columns_)-std::max(column,view.left_);
                result.append(width,ch=='\t'?' ':ch);
            }
            column=next;
        }
        if(active){
            result+="\x1b[0m";
        }
        return result;
    }
    //【ADV】先绘制正文再绘制底栏，最后按终端从一开始的坐标恢复光标
    std::string Renderer::Render(const Buffer& buffer,const Window& window,const RenderState& state) const{
        //【ADV】已经扣除行号栏的正文范围
        const auto& view=window.GetViewport();
        //【ADV】正文中的显示坐标
        Position cursor=window.GetCursor();
        //【ADV】绘制期间隐藏光标
        std::string frame="\x1b[?25l\x1b[H";
        //【ADV】依次输出屏幕上的每一行
        for(size_t i=0;i<view.rows_;i++){
            //【ADV】屏幕行对应的文件行
            size_t row=view.top_+i;
            frame+="\x1b[2K";
            if(row<buffer.GetLineCount()){
                frame+=Number(row,cursor.row_,state);
                frame+=Display(buffer.GetLineAt(row),row,view,state);
            }
            else{
                frame+='~';
            }
            frame+="\r\n";
        }
        //【ADV】底栏使用完整终端宽度
        size_t width=view.columns_+state.width_;
        //【ADV】终端光标行
        size_t row=cursor.row_-view.top_+1;
        //【ADV】终端光标列
        size_t col=cursor.column_-view.left_+state.width_+1;
        //【ADV】出错时优先显示错误提示
        std::string bottom=state.message_;
        if(state.mode_==Mode::CommandLine){
            bottom=state.prompt_+state.command_;
            //【ADV】查找串输入期间保留正文光标，只有冒号命令把光标移到底栏
            if(state.prompt_==':'){
                row=view.rows_+1;
                col=std::min(width,bottom.size()+1);
            }
        }
        else if(bottom.empty()){
            //【ADV】结束或取消查找时恢复原模式提示，覆盖底栏上残留的查找串
            bottom=state.mode_==Mode::Normal?"-- NORMAL --":state.mode_==Mode::Insert?"-- INSERT --":
                state.mode_==Mode::Visual?"-- VISUAL --":"-- VISUAL LINE --";
        }
        frame+="\x1b[2K"+bottom.substr(0,width);
        frame+="\x1b["+std::to_string(row)+";"+std::to_string(col)+"H\x1b[?25h";
        return frame;
    }
}
