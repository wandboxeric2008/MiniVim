#include"Editor.hpp"
#include<algorithm>

namespace sjtu{
    //【ADV】按空白行划分段落，段落间的空白只作为分隔，不消耗段落数
    Range Editor::Paragraph(bool around,size_t count) const{
        //【ADV】向上寻找本段起点
        size_t first=Cursor().row_;
        //【ADV】向下扩展到最后一个要求的段落
        size_t last=first;
        //【ADV】用于限制向下查找
        size_t rows=buffer_.GetLineCount();
        //【ADV】只有空格或制表符的行也能分隔段落
        auto blank=[this](size_t row){
            return Line(row).find_first_not_of(" \t")==std::string::npos;
        };
        //【ADV】起点在分隔行上时优先保留前导空白
        bool space=blank(first);
        while(first&&blank(first-1)==space){
            first--;
        }
        //【ADV】在分隔行上单独选择内含段落时，只取这一组空白行
        bool only_blank=space&&!around&&count==1;
        while(true){
            //【ADV】这一组连续行是否都是空白
            bool empty=blank(last);
            while(last+1<rows&&blank(last+1)==empty){
                last++;
            }
            if(only_blank||(!empty&&!--count)||last+1==rows){
                break;
            }
            last++;
        }
        if(around&&!space){
            if(last+1==rows){
                while(first&&blank(first-1)){
                    first--;
                }
            }
            else{
                while(last+1<rows&&blank(last+1)){
                    last++;
                }
            }
        }
        return {{first,0},{last,0},true};
    }
    //【ADV】将跨行文本对象暂时展开为带换行的字符串，得到范围后再换回行列
    std::optional<Range> Editor::Object(EditorAction action) const{
        //【ADV】对象的种类
        char key=action.key_;
        //【ADV】是否包含分隔符或外围空白
        bool around=action.prefix_=='a';
        //【ADV】单词数、段落数或括号嵌套层数
        size_t count=action.count_;
        //【ADV】对象查找的起点
        Position pos=Cursor();
        if(key=='p'){
            return Paragraph(around,count);
        }
        if(In(key,"\"'`")){
            //【ADV】引号只在同一行内匹配
            const auto& line=Line(pos.row_);
            //【ADV】未闭合的引号
            size_t left=std::string::npos;
            //【ADV】从行首开始逐对匹配
            for(size_t i=0;i<line.size();i++){
                if(line[i]!=key||Escaped(line,i)){
                    continue;
                }
                if(left==std::string::npos){
                    left=i;
                }
                else if(i>=pos.column_){
                    //【ADV】结束位置不包含在选区内
                    size_t right=i+around;
                    left+=!around;
                    if(around){
                        while(right<line.size()&&In(line[right]," \t")){
                            right++;
                        }
                        if(right==i+1){
                            while(left&&In(line[left-1]," \t")){
                                left--;
                            }
                        }
                    }
                    return Range{{pos.row_,left},{pos.row_,right},false};
                }
                else{
                    left=std::string::npos;
                }
            }
            return {};
        }
        //【ADV】按文件顺序拼接的各行
        std::string text;
        //【ADV】各行首字节在拼接串中的下标
        std::vector<size_t> offsets;
        //【ADV】保留行间换行供跨行对象使用
        for(const auto& line:buffer_.lines_){
            offsets.push_back(text.size());
            text+=line;
            text+='\n';
        }
        text.pop_back();
        //【ADV】取不大于目标下标的最后一个行首
        auto locate=[&offsets](size_t index){
            //【ADV】所属行号
            size_t row=std::upper_bound(offsets.begin(),offsets.end(),index)-offsets.begin()-1;
            return Position{row,index-offsets[row]};
        };
        //【ADV】光标的绝对下标
        size_t cursor=offsets[pos.row_]+pos.column_;
        //【ADV】对象起点
        size_t left=cursor;
        //【ADV】对象之后的第一个字节
        size_t right=cursor;
        if(In(key,"wWs")){
            if(cursor>=text.size()){
                return {};
            }
            //【ADV】句子和单词都以这些字符作为空白
            auto space=[&text](size_t i){
                return In(text[i]," \t\n");
            };
            //【ADV】依次保存各个单词、句子与空白段的起点
            std::vector<size_t> cuts;
            //【ADV】每轮至少消耗一个字符
            for(size_t i=0;i<text.size();){
                cuts.push_back(i);
                if(key!='s'){
                    //【ADV】连续同类字符归为一组
                    int type=WordType(text[i++],key=='W');
                    while(i<text.size()&&WordType(text[i],key=='W')==type&&text[i]!='\n'&&text[i-1]!='\n'){
                        i++;
                    }
                }
                else if(space(i)){
                    while(i<text.size()&&space(i)){
                        i++;
                    }
                }
                else{
                    while(i<text.size()){
                        if(In(text[i++],".!?")){
                            while(i<text.size()&&In(text[i],")]\"'")){
                                i++;
                            }
                            if(i==text.size()||space(i)){
                                break;
                            }
                        }
                        if(i+1<text.size()&&text[i]=='\n'&&text[i+1]=='\n'){
                            break;
                        }
                    }
                }
            }
            //【ADV】起点所在分组
            size_t index=std::upper_bound(cuts.begin(),cuts.end(),cursor)-cuts.begin()-1;
            //【ADV】已有非单字符选区时，从它的末尾继续选词，保留原选区起点
            bool extend=Visual()&&visual_object_&&anchor_<pos&&!visual_object_->line;
            if(extend){
                index=std::lower_bound(cuts.begin(),cuts.end(),cursor+1)-cuts.begin();
                if(index==cuts.size()){
                    return {};
                }
            }
            left=cuts[index];
            while(index<cuts.size()){
                //【ADV】外围对象只计算实际的词或句子
                bool blank=space(cuts[index++]);
                //【ADV】单词内含对象把空白单独计数，连续选句时只计算句子
                if((!blank||(!around&&(key!='s'||left==cuts[index-1])))&&!--count){
                    break;
                }
            }
            right=index<cuts.size()?cuts[index]:text.size();
            if(around&&!space(left)){
                //【ADV】优先取尾随空白，没有时再取前导空白
                size_t end=right;
                while(right<text.size()&&space(right)&&text[right]!='\n'){
                    right++;
                }
                if(end==right){
                    while(left&&space(left-1)&&text[left-1]!='\n'){
                        left--;
                    }
                }
            }
            if(extend){
                left=offsets[anchor_.row_]+anchor_.column_;
            }
        }
        else{
            //【ADV】按相邻位置保存左右括号
            const std::string pairs="()[]{}<>";
            //【ADV】兼容两种块对象别名
            size_t index=pairs.find(key=='b'?'(':key=='B'?'{':key);
            if(index==std::string::npos){
                return {};
            }
            //【ADV】本次只检查这一种左括号
            char open=pairs[index/2*2];
            //【ADV】与之对应的右括号
            char close=pairs[index/2*2+1];
            //【ADV】从外到内尚未闭合的左括号
            std::vector<size_t> stack;
            //【ADV】是否已经找到指定层数
            bool found=false;
            //【ADV】光标不在圆括号中时只允许向后找一次，后续并列的块不能当作外层
            bool searched=false;
            //【ADV】遇到右括号时优先得到最内层范围
            for(size_t i=0;i<text.size();i++){
                if((text[i]==open||text[i]==close)&&Escaped(text,i)){
                    continue;
                }
                if(text[i]==open){
                    if(i>cursor&&stack.empty()){
                        if(open!='('||searched||count!=action.count_){
                            break;
                        }
                        searched=true;
                        cursor=i;
                    }
                    stack.push_back(i);
                }
                else if(text[i]==close&&!stack.empty()){
                    left=stack.back();
                    stack.pop_back();
                    //【ADV】已有非单字符选区时，重复选择括号对象要向外再扩一层
                    if(Visual()&&visual_object_&&anchor_<pos){
                        //【ADV】把当前选区也转换成绝对下标，排除已经完全选中的内层
                        size_t begin=offsets[anchor_.row_]+anchor_.column_;
                        if(left+!around>begin||(left+!around==begin&&i+around<=cursor+1)){
                            continue;
                        }
                    }
                    if(left<=cursor&&cursor<=i&&!--count){
                        left+=!around;
                        right=i+around;
                        found=true;
                        break;
                    }
                }
            }
            if(!found||left>=right){
                return {};
            }
        }
        return Range{locate(left),locate(right),false};
    }
}
