#include"Editor.hpp"
#include"TextLayout.hpp"
#include<algorithm>

namespace sjtu{
    //【ADV】抽取范围内的原文，整行寄存器额外保留最后的换行
    void Editor::Yank(Range range,bool allow_empty){
        //【ADV】先组装完整内容再同时更新两个寄存器
        Register value;
        value.line=range.line;
        //【ADV】首尾两行可能只取一部分
        for(size_t row=range.first.row_;row<=range.last.row_;row++){
            //【ADV】本行第一个被选字符
            size_t left=!range.line&&row==range.first.row_?range.first.column_:0;
            //【ADV】本行右边界
            size_t right=!range.line&&row==range.last.row_?range.last.column_:Line(row).size();
            value.text+=Line(row).substr(left,right-left);
            if(range.line||row<range.last.row_){
                value.text+='\n';
            }
        }
        //【ADV】显式复制末尾空行时，空文本也要覆盖原寄存器
        if(allow_empty||!value.text.empty()){
            unnamed_=value;
            //【ADV】只对当前命令生效的命名寄存器
            char reg=current_.action.reg_;
            if(reg){
                registers_[reg-'a']=std::move(value);
            }
        }
    }
    //【ADV】删除选中的行或字符，跨行字符删除拼接剩余两端
    void Editor::Remove(Range range,bool change){
        //【ADV】删除前先取出需要保留的片段
        auto& lines=buffer_.lines_;
        //【ADV】删除所及的第一行
        size_t first=range.first.row_;
        //【ADV】删除所及的最后一行
        size_t last=range.last.row_;
        if(range.line){
            lines.erase(lines.begin()+first,lines.begin()+last+1);
            MoveMarks(first,last-first+1,change);
            buffer_.Touch(change||!lines.empty());
            if(change||lines.empty()){
                lines.insert(lines.begin()+first,"");
            }
        }
        else if(range.first<range.last){
            lines[first].erase(range.first.column_,first==last?range.last.column_-range.first.column_:std::string::npos);
            if(first!=last){
                lines[first]+=lines[last].substr(range.last.column_);
                lines.erase(lines.begin()+first+1,lines.begin()+last+1);
                //【ADV】可视选区恰好删掉整段行首到行首的内容时，后一行的正文和标记一起上移
                bool whole=current_.selection.rows&&range.first.column_==0&&range.last.column_==0;
                MoveMarks(whole?first:first+1,last-first,0);
            }
            buffer_.Touch();
        }
    }
    //【ADV】按显示宽度重建前导空白，真正的空行不添加缩进
    void Editor::Shift(Range range,bool right){
        //【ADV】排除恰好落在下一行第零列的开区间终点
        size_t last=range.last.row_;
        if(!range.line&&!range.last.column_&&last>range.first.row_){
            last--;
        }
        //【ADV】每行只缩进一级
        for(size_t row=range.first.row_;row<=last;row++){
            //【ADV】修改前的行内容
            const auto& line=Line(row);
            if(line.empty()){
                continue;
            }
            //【ADV】正文开始的字节位置
            size_t index=std::min(line.size(),line.find_first_not_of(" \t"));
            //【ADV】展开制表符后的缩进宽度
            size_t width=BufferColumnToRenderColumn(line,index);
            //【ADV】调整后的空格数
            size_t target=right?width+4:width-std::min<size_t>(width,4);
            //【ADV】用空格统一替换原缩进
            std::string spaces(target,' ');
            if(line.compare(0,index,spaces)!=0){
                buffer_.ReplaceChars(row,0,index,spaces);
            }
        }
        First(range.first.row_);
    }
    //【ADV】翻转范围内的英文字母，数字和标点只占用次数
    void Editor::ToggleCase(Range range){
        //【ADV】没有字母时不建立历史节点
        bool changed=false;
        //【ADV】逐行处理，跳过换行
        for(size_t row=range.first.row_;row<=range.last.row_;row++){
            //【ADV】直接改写字母所在的字节
            auto& line=buffer_.lines_[row];
            //【ADV】本行起点
            size_t start=!range.line&&row==range.first.row_?range.first.column_:0;
            //【ADV】本行结束位置
            size_t end=!range.line&&row==range.last.row_?range.last.column_:line.size();
            //【ADV】大小写字母的编码相差32
            for(size_t i=start;i<end;i++){
                //【ADV】待判断的字符
                char& ch=line[i];
                if((ch>='A'&&ch<='Z')||(ch>='a'&&ch<='z')){
                    ch^=32;
                    changed=true;
                }
            }
        }
        if(changed){
            buffer_.Touch();
        }
        Place(current_.selection.rows?range.first:range.last);
    }
    //【ADV】统一处理操作符、快捷删除和可视选区，空修改仍允许进入插入模式
    void Editor::Operate(Range range,char op){
        //【ADV】操作之前的光标
        Position pos=Cursor();
        //【ADV】退出可视模式前保存选择形状
        bool visual=Visual();
        if(visual){
            visual_object_.reset();
            current_.selection=Shape(range);
            selection_=current_.selection;
            mode_=Mode::Normal;
        }
        //【ADV】行末虚拟格没有可删的字节，但缩进仍作用于光标所在的整行
        if(!range.line&&!(range.first<range.last)&&op!='c'&&!(visual&&In(op,"<>"))){
            //【ADV】末尾空行可以复制空串，零字节文件的占位行则保留原寄存器
            if(visual&&op=='y'&&Line(pos.row_).empty()&&(pos.row_||buffer_.newline_)){
                Yank(range,true);
            }
            if(visual){
                Place(range.first);
            }
            return;
        }
        //【ADV】最早受影响的行
        size_t first=range.first.row_;
        //【ADV】最晚受影响的行
        size_t last=range.last.row_;
        //【ADV】整段只留下两侧空白时，D和相同次数的d$都按整行删除
        if(!visual&&op=='d'&&!range.line&&first!=last&&
            Line(first).substr(0,range.first.column_).find_first_not_of(" \t")==std::string::npos&&
            Line(last).find_first_not_of(" \t",range.last.column_)==std::string::npos){
            range.line=true;
        }
        //【ADV】删空文件后只剩占位行，它不是一个可以再次复制或删除的空行
        if(range.line&&!buffer_.newline_&&buffer_.GetLineCount()==1&&Line(0).empty()&&In(op,"dy")){
            return;
        }
        if(In(op,"dcy")){
            Yank(range);
        }
        if(op=='y'){
            if(visual||!range.line||first<pos.row_){
                Place(range.first);
            }
            return;
        }
        //【ADV】撤销和重做共同使用的坐标
        Position restore=range.first;
        if(!visual){
            if(range.line||In(op,"<>")){
                restore.column_=op=='d'&&first==pos.row_?pos.column_:0;
            }
            if(In(current_.action.key_,"DC")&&!current_.action.op_){
                restore=pos;
            }
        }
        Begin(restore);
        if(In(op,"<>")){
            Shift(range,op=='>');
        }
        else if(op=='~'){
            ToggleCase(range);
        }
        else{
            Remove(range,op=='c');
            if(op=='c'){
                EnterInsert({first,range.line?0:range.first.column_});
                return;
            }
            if(range.line){
                First(first);
            }
            else{
                Place(range.first);
            }
        }
        Commit();
    }
    //【ADV】从当前位置连接若干行，每次只在需要时加一个分隔空格
    void Editor::JoinLines(size_t count){
        //【ADV】最终列记为最后一次连接前的长度
        Position pos=Cursor();
        Begin(pos);
        count=std::min(std::max<size_t>(2,count),buffer_.GetLineCount()-pos.row_);
        //【ADV】合并时先读取所有后续行，最后一次性删除，避免每次都搬移余下的行
        for(size_t i=1;i<count;i++){
            //【ADV】已经合并的内容
            auto& line=buffer_.lines_[pos.row_];
            //【ADV】下一行保留去掉缩进后的部分
            const auto& next=Line(pos.row_+i);
            //【ADV】首个非空白字节
            size_t index=next.find_first_not_of(" \t");
            pos.column_=line.size();
            if(index!=std::string::npos){
                if(!line.empty()&&!In(line.back()," \t")&&next[index]!=')'){
                    line+=' ';
                }
                line+=next.substr(index);
            }
        }
        if(count>1){
            //【ADV】被合并的第一条后续行
            auto begin=buffer_.lines_.begin()+pos.row_+1;
            buffer_.lines_.erase(begin,begin+(count-1));
            MoveMarks(pos.row_+1,count-1,0);
            buffer_.Touch();
            Place(pos);
        }
        Commit();
    }
    //【ADV】替换需要足够多的字符，失败时不动光标和历史
    void Editor::ReplaceChar(size_t count,char value){
        //【ADV】替换起点
        Position pos=Cursor();
        if((!Printable(value)&&value!='\t')||count>Line(pos.row_).size()-pos.column_){
            return;
        }
        Begin(pos);
        buffer_.ReplaceChars(pos.row_,pos.column_,count,std::string(count,value));
        pos.column_+=count-1;
        Place(pos);
        //【ADV】先按字节找到最后一次替换的位置，再按新行的制表位修正显示列
        if(value=='\t'){
            window_.AlignTab(buffer_);
        }
        Commit();
    }
}
