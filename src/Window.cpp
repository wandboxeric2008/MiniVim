#include"Window.hpp"
#include"TextLayout.hpp"
#include"Key.hpp"
#include<algorithm>

namespace sjtu{
    //【ADV】正文至少留一行一列，底部另留一行显示提示
    void Window::Resize(ScreenSize terminal_size){
        viewport_.columns_=std::max<size_t>(1,terminal_size.columns_);
        viewport_.rows_=std::max<size_t>(2,terminal_size.rows_)-1;
    }
    //【ADV】仅在光标越过视口时滚动刚好足够的距离
    void Window::EnsureCursorVisible(const Buffer& buffer){
        viewport_.top_=std::min(viewport_.top_,buffer.GetLineCount()-1);
        viewport_.top_=std::min(viewport_.top_,cursor_.row_);
        viewport_.left_=std::min(viewport_.left_,cursor_.column_);
        if(cursor_.row_>=viewport_.top_+viewport_.rows_){
            viewport_.top_=cursor_.row_+1-viewport_.rows_;
        }
        if(cursor_.column_>=viewport_.left_+viewport_.columns_){
            viewport_.left_=cursor_.column_+1-viewport_.columns_;
        }
    }
    //返回零基行号和屏幕显示列
    const Position& Window::GetCursor() const{
        return cursor_;
    }
    //返回当前可见区域，列偏移不含行号栏
    const Viewport& Window::GetViewport() const{
        return viewport_;
    }
    //【ADV】从屏幕列反查正文中的字节下标
    size_t Window::CursorIndex(const Buffer& buffer) const{
        return RenderColumnToBufferColumn(buffer.GetLineAt(cursor_.row_),cursor_.column_);
    }
    //【ADV】将过长的目标列限制到合法字符上，插入时允许多停一格
    void Window::SetCursor(const Buffer& buffer,Position position,bool allow_line_end){
        cursor_.row_=std::min(position.row_,buffer.GetLineCount()-1);
        //【ADV】处理制表符时必须用目标行
        const auto& line=buffer.GetLineAt(cursor_.row_);
        //【ADV】目标字符的字节位置
        size_t index=RenderColumnToBufferColumn(line,position.column_);
        if(!allow_line_end&&index&&!line.empty()&&index==line.size()){
            index--;
        }
        cursor_.column_=BufferColumnToRenderColumn(line,index);
        desired_column_=cursor_.column_;
    }
    //【ADV】字节下标不能直接当显示列，先算出制表符占据的宽度
    void Window::SetCursorToIndex(const Buffer& buffer,size_t row,size_t index,bool insert){
        row=std::min(row,buffer.GetLineCount()-1);
        //【ADV】修正行号后的目标行
        const auto& line=buffer.GetLineAt(row);
        SetCursor(buffer,{row,BufferColumnToRenderColumn(line,std::min(index,line.size()))},insert);
    }
    //【ADV】定位到制表符的最后一格，反查字节下标时仍指向同一个制表符
    void Window::AlignTab(const Buffer& buffer){
        //【ADV】当前行的原始字节串
        const auto& line=buffer.GetLineAt(cursor_.row_);
        //【ADV】按字符而非显示宽度计算的下标
        size_t index=CursorIndex(buffer);
        if(index<line.size()&&line[index]=='\t'){
            cursor_.column_=BufferColumnToRenderColumn(line,index+1)-1;
            desired_column_=cursor_.column_;
        }
    }
    //【ADV】上下移动时保留期望列，短行只影响本次实际落点
    void Window::Vertical(const Buffer& buffer,size_t row,bool visual){
        //【ADV】保存原来的期望列，包括行尾标记
        size_t desired=desired_column_;
        //【ADV】字符可视模式允许停在换行格，经过短行后仍能回到原来的目标列
        SetCursor(buffer,{row,desired},visual);
        //【ADV】可视模式落在制表符时显示在末格，普通模式只在原目标正好是末格时恢复这一格
        if(visual||(desired>cursor_.column_&&desired!=std::string::npos&&NextScreenColumn(cursor_.column_,'\t')-1==desired)){
            AlignTab(buffer);
        }
        desired_column_=desired;
    }
    //【ADV】保留原来的两参数入口，未指定次数时只移动一次
    void Window::ApplyMotion(const Buffer& buffer,Motion motion){
        ApplyMotion(buffer,motion,1);
    }
    //【ADV】按次数移动，行末使用最大值表示以后上下移动也要尽量到行末
    void Window::ApplyMotion(const Buffer& buffer,Motion motion,size_t count,bool visual){
        //【ADV】出发的行号
        size_t row=cursor_.row_;
        //【ADV】文件末行下标
        size_t last=buffer.GetLineCount()-1;
        //【ADV】左右移动按字符数计算
        size_t index=CursorIndex(buffer);
        if(motion==Motion::Up||motion==Motion::Down){
            Vertical(buffer,motion==Motion::Up?row-std::min(row,count):std::min(last,row+count),visual);
        }
        else if(motion==Motion::Left||motion==Motion::Right){
            //【ADV】普通模式停在末字符，可视模式还能向右选中一格换行
            size_t length=buffer.GetLineAt(row).size();
            //【ADV】右侧边界按字节计算，空行只有第零列
            size_t end=visual||!length?length:length-1;
            //【ADV】移动后的下标
            size_t target=motion==Motion::Left?index-std::min(index,count):std::min(end,index+count);
            if(target!=index){
                SetCursorToIndex(buffer,row,target,visual);
                //【ADV】从两侧移到制表符时与替换成制表符后的落点一致，下一次移动仍只跨一个字符
                if(target<length&&buffer.GetLineAt(row)[target]=='\t'){
                    AlignTab(buffer);
                }
            }
        }
        else if(motion==Motion::LineStart){
            SetCursorToIndex(buffer,row,0);
        }
        else if(motion==Motion::LineEnd){
            if(row!=last||count==1){
                //【ADV】可视模式的行尾是最后一个字符之后的换行格
                SetCursorToIndex(buffer,std::min(last,row+count-1),std::string::npos,visual);
            }
            desired_column_=std::string::npos;
        }
        else{
            if(motion!=Motion::FirstNonBlank){
                row=std::min(last,count-1);
            }
            SetCursorToIndex(buffer,row,buffer.GetLineAt(row).find_first_not_of(' '));
        }
    }
    //【ADV】调整视口顶部，单行滚动只在光标被挤出时移动，半屏滚动同时移动光标
    void Window::Scroll(const Buffer& buffer,char key,size_t count,bool counted){
        //【ADV】可用的正文高度
        size_t height=viewport_.rows_;
        //【ADV】顶部最多滚到最后一行
        size_t last=buffer.GetLineCount()-1;
        //【ADV】滚动前光标所在行
        size_t row=cursor_.row_;
        if(key=='t'||key=='z'||key=='b'){
            if(counted){
                ApplyMotion(buffer,Motion::FileStart,count);
                row=cursor_.row_;
            }
            //【ADV】光标在屏幕上的目标行
            size_t offset=key=='t'?0:key=='z'?(height-1)/2:height-1;
            viewport_.top_=row-std::min(row,offset);
            return;
        }
        //【ADV】是否按半屏移动
        bool half=key==ControlKey('d')||key==ControlKey('u');
        //【ADV】是否向文件末尾移动
        bool down=key==ControlKey('e')||key==ControlKey('d');
        //【ADV】实际滚动步长
        size_t step=half&&!counted?std::max<size_t>(1,height/2):count;
        //【ADV】直接更新视口首行
        size_t& top=viewport_.top_;
        top=down?std::min(last,top+step):top-std::min(top,step);
        if(half){
            row=down?std::min(last,row+step):row-std::min(row,step);
        }
        Vertical(buffer,std::clamp(row,top,std::min(last,top+height-1)));
    }
}
