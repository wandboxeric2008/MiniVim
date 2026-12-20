#include"Editor.hpp"
#include<algorithm>

namespace sjtu{
    //【ADV】计算单词移动的落点，空行独立成词，向前找词尾时跳过空行
    Position Editor::Word(EditorAction action) const{
        //【ADV】每一步开始时的位置
        Position pos=Cursor();
        //【ADV】决定词的大小和方向
        char key=action.key_;
        //【ADV】大单词忽略标点分类
        bool big=In(key,"WBE");
        //【ADV】反向寻找上一个边界
        bool back=In(key,"bB")||action.prefix_=='g';
        //【ADV】寻找词尾而非词首
        bool end=In(key,"eE");
        //【ADV】还需经过的单词数
        size_t left=action.count_;
        //【ADV】正在查找的行
        size_t row=pos.row_;
        while(true){
            //【ADV】本行正文
            const auto& line=Line(row);
            //【ADV】空行保留一个可停的位置
            size_t length=std::max<size_t>(1,line.size());
            //【ADV】按方向逐个检查可能的边界
            for(size_t i=0;i<length;i++){
                //【ADV】反向时从行尾开始
                size_t col=back?length-1-i:i;
                //【ADV】可能的下一处落点
                Position candidate{row,col};
                if(back?!(candidate<pos):!(pos<candidate)){
                    continue;
                }
                //【ADV】向前的e不在空行停留
                bool match=line.empty()&&(back||!end);
                if(!line.empty()){
                    //【ADV】当前字符的单词类别
                    int type=WordType(line[col],big);
                    match=type&&(end?(col+1==length||WordType(line[col+1],big)!=type):
                        (!col||WordType(line[col-1],big)!=type));
                }
                if(match&&!--left){
                    return candidate;
                }
            }
            //【ADV】按词操作到达文件末尾时，即使次数尚未用完也要包含最后一个字符
            if(!back&&!end&&action.op_&&(left==1||row+1==buffer_.GetLineCount())){
                return {row,line.size()};
            }
            if(back&&!row){
                return {};
            }
            if(!back&&row+1==buffer_.GetLineCount()){
                return {row,length-1};
            }
            if(back){
                row--;
            }
            else{
                row++;
            }
        }
    }
    //【ADV】记录所有允许重叠的匹配，取余后直接定位，避免大次数反复扫描
    std::optional<Position> Editor::Search(bool reverse,size_t count) const{
        if(pattern_.empty()){
            return {};
        }
        //【ADV】按文本顺序排列的匹配起点
        std::vector<Position> hits;
        //【ADV】查找不跨越换行
        for(size_t row=0;row<buffer_.GetLineCount();row++){
            //【ADV】本行待查文本
            const auto& line=Line(row);
            //【ADV】下次只越过一个字符
            for(size_t col=line.find(pattern_);col!=std::string::npos;col=line.find(pattern_,col+1)){
                hits.push_back({row,col});
            }
        }
        if(hits.empty()){
            return {};
        }
        //【ADV】完整绕行一次经过的匹配数
        size_t total=hits.size();
        if(reverse){
            //【ADV】第一个不早于光标的位置
            size_t index=std::lower_bound(hits.begin(),hits.end(),Cursor())-hits.begin();
            return hits[(index+total-count%total)%total];
        }
        //【ADV】严格晚于光标的位置
        size_t index=std::upper_bound(hits.begin(),hits.end(),Cursor())-hits.begin();
        return hits[(index+count-1)%total];
    }
    //【ADV】统计字符左侧连续反斜杠，奇数个时该字符被转义
    bool Escaped(const std::string& line,size_t col){
        //【ADV】反斜杠串的起点
        size_t begin=col;
        while(begin&&line[begin-1]=='\\'){
            begin--;
        }
        return (col-begin)%2;
    }
    //【ADV】从本行首个候选括号出发，只统计同种括号的深度
    std::optional<Position> Editor::Bracket() const{
        //【ADV】开始查找候选的坐标
        Position pos=Cursor();
        //【ADV】相邻的两个字符互相配对
        const std::string pairs="()[]{}";
        //【ADV】只试第一个候选
        size_t start=Line(pos.row_).find_first_of(pairs,pos.column_);
        if(start==std::string::npos){
            return {};
        }
        //【ADV】出发括号，可能是右括号
        char open=Line(pos.row_)[start];
        //【ADV】奇数下标表示向前回溯
        size_t index=pairs.find(open);
        //【ADV】对应的另一半
        char close=pairs[index^1];
        //【ADV】转义括号只与同类配对
        bool escaped=Escaped(Line(pos.row_),start);
        //【ADV】起点是否在成对双引号内
        bool inside=false;
        //【ADV】尚未抵消的同类括号数
        size_t depth=0;
        //【ADV】当前扫描的行
        size_t row=pos.row_;
        while(true){
            //【ADV】引号只在本行内成对
            const auto& line=Line(row);
            //【ADV】标出每对双引号内部的字节
            std::vector<bool> quoted(line.size());
            //【ADV】尚未配对的左引号
            size_t left=std::string::npos;
            //【ADV】跳过转义的双引号
            for(size_t i=0;i<line.size();i++){
                if(line[i]=='"'&&!Escaped(line,i)){
                    if(left==std::string::npos){
                        left=i;
                    }
                    else{
                        std::fill(quoted.begin()+left+1,quoted.begin()+i,true);
                        left=std::string::npos;
                    }
                }
            }
            if(row==pos.row_){
                inside=quoted[start];
            }
            //【ADV】按出发括号决定扫描方向
            for(size_t i=0;i<line.size();i++){
                //【ADV】当前检查的字符位置
                size_t col=index%2?line.size()-i-1:i;
                if(row==pos.row_&&(index%2?col>start:col<start)){
                    continue;
                }
                if((quoted[col]&&!inside)||(line[col]!=open&&line[col]!=close)||Escaped(line,col)!=escaped){
                    continue;
                }
                if(line[col]==open){
                    depth++;
                }
                else if(!--depth){
                    return Position{row,col};
                }
            }
            if(index%2){
                if(!row){
                    break;
                }
                row--;
            }
            else if(++row==buffer_.GetLineCount()){
                break;
            }
        }
        return {};
    }
    //【ADV】先在窗口副本上试算，操作符只取得范围，失败不改变原光标
    void Editor::Move(EditorAction action){
        //【ADV】操作前位置
        Position start=Cursor();
        //【ADV】保留期望列的临时窗口
        Window trial=window_;
        //【ADV】移动命令的主键
        char key=action.key_;
        //【ADV】两侧次数相乘的结果
        size_t count=action.count_;
        //【ADV】是否形成整行范围
        bool line=false;
        //【ADV】字符范围是否包含较晚的端点
        bool inclusive=false;
        //【ADV】失败时没有落点
        std::optional<Position> target;
        if(action.motion_){
            line=In(key,"jkgG");
            inclusive=key=='$';
            if(key=='G'&&!action.counted_){
                count=buffer_.GetLineCount();
            }
            //【ADV】只给字符可视模式开放行末位置，普通操作符仍用原来的边界
            trial.ApplyMotion(buffer_,*action.motion_,count,mode_==Mode::Visual);
            target=Position{trial.GetCursor().row_,trial.CursorIndex(buffer_)};
            if(action.op_&&((In(key,"jk")&&target->row_==start.row_)||
                (key=='$'&&count>1&&start.row_+1==buffer_.GetLineCount()))){
                return;
            }
            if(key=='l'&&action.op_){
                target->column_=std::min(Line(start.row_).size(),start.column_+count);
            }
        }
        else if(In(key,"webWEB")){
            //【ADV】空行本身是一个词，对它执行单次删除时应删除整条空行
            if(action.op_=='d'&&In(key,"wW")&&count==1&&Line(start.row_).empty()){
                Operate({start,start,true},'d');
                return;
            }
            //【ADV】非空白处的修改按课程约定直接使用对应的词尾移动，包括从词尾出发的情况
            if(action.op_=='c'&&In(key,"wW")&&start.column_<Line(start.row_).size()&&
                WordType(Line(start.row_)[start.column_],key=='W')){
                action.key_=key=='w'?'e':'E';
            }
            target=Word(action);
            inclusive=In(action.key_,"eE");
        }
        else if(key=='%'&&action.counted_&&count<=100){
            //【ADV】拆开乘法以免行数过大时溢出
            size_t rows=buffer_.GetLineCount();
            trial.ApplyMotion(buffer_,Motion::FileStart,rows/100*count+(rows%100*count+99)/100);
            target=Position{trial.GetCursor().row_,trial.CursorIndex(buffer_)};
            line=true;
        }
        else if(key=='%'&&!action.counted_){
            target=Bracket();
            inclusive=true;
        }
        else if(In(key,"/?nN")){
            target=Search(backward_!=(key=='N'),count);
        }
        else if((key=='`'||key=='\'')&&action.argument_>='a'&&action.argument_<='z'){
            target=marks_[action.argument_-'a'];
            if(target){
                target->column_=std::min(target->column_,std::max<size_t>(1,Line(target->row_).size())-1);
            }
        }
        if(!target){
            return;
        }
        if(!action.op_){
            visual_object_.reset();
            if(action.motion_){
                window_=trial;
                //【ADV】向右选中制表符时光标落在末格，向左选中时仍停在起始格
                if(mode_==Mode::Visual&&key=='l'&&start<*target){
                    window_.AlignTab(buffer_);
                }
            }
            else{
                Place(*target);
            }
            return;
        }
        //【ADV】先排序再处理包含型终点
        Range range{std::min(start,*target),std::max(start,*target),line};
        if(inclusive&&range.last.column_<Line(range.last.row_).size()){
            range.last.column_++;
        }
        Operate(range,action.op_);
    }
}
