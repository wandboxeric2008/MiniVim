#include"Editor.hpp"
#include<algorithm>

namespace sjtu{
    //【ADV】修改前暂存整份正文，提交时再去掉两端未变的行
    void Editor::Begin(Position cursor){
        pending_.before={buffer_.lines_,marks_,buffer_.version_,buffer_.newline_};
        pending_.cursor=cursor;
        pending_.row=0;
    }
    //【ADV】没有有效操作时保留重做分支，净变化为零的有效操作只建立撤销记录
    void Editor::Commit(){
        //【ADV】编辑开始时的各行
        auto& old=pending_.before.lines;
        //【ADV】编辑完成时的各行
        const auto& now=buffer_.lines_;
        if(buffer_.version_==pending_.before.version){
            pending_={};
            return;
        }
        if(current_.action.key_!='U'&&old!=now){
            repeat_=current_;
        }
        if(old.size()!=now.size()){
            saved_line_.reset();
        }
        else if(current_.action.key_!='U'){
            //【ADV】用第一处实际修改所在行建立行快照
            Position pos=pending_.cursor;
            //【ADV】只在行数不变时寻找本条命令首次改动的行
            size_t row=0;
            while(row<old.size()&&old[row]==now[row]){
                row++;
            }
            if(row<old.size()){
                pos.row_=row;
            }
            if(pos.row_<old.size()&&(!saved_line_||saved_line_->cursor.row_!=pos.row_)){
                saved_line_=SavedLine{pos,old[pos.row_]};
            }
        }
        //【ADV】同组后续修改只更新行快照与重复记录，避免为每一步都保留整行副本
        if(!group_){
            group_=std::move(pending_);
        }
        else{
            group_->edits.insert(group_->edits.end(),pending_.edits.begin(),pending_.edits.end());
        }
        pending_={};
        if(!depth_){
            FinishGroup();
        }
    }
    //【ADV】只保留同一组修改前后有差别的行，不再次改动行快照或重复命令
    void Editor::FinishGroup(){
        if(!group_){
            return;
        }
        //【ADV】第一条有效编辑之前的完整正文
        auto& old=group_->before.lines;
        //【ADV】最后一条有效编辑之后的完整正文
        const auto& now=buffer_.lines_;
        //【ADV】跳过相同前缀后首个发生变化的行
        size_t& start=group_->row;
        while(start<old.size()&&start<now.size()&&old[start]==now[start]){
            start++;
        }
        //【ADV】两边相同且不与前缀重叠的尾部行数
        size_t tail=0;
        while(tail+start<old.size()&&tail+start<now.size()&&old[old.size()-1-tail]==now[now.size()-1-tail]){
            tail++;
        }
        group_->after={{now.begin()+start,now.end()-tail},marks_,buffer_.version_,buffer_.newline_};
        old=std::vector<std::string>(old.begin()+start,old.end()-tail);
        history_.resize(applied_);
        history_.push_back(std::move(*group_));
        applied_++;
        group_.reset();
    }
    //【ADV】行内操作不改变标记的字节列，删除标记所在的整行才使其失效
    void AdjustMark(std::optional<Position>& mark,size_t row,size_t erased,size_t added){
        if(!mark||mark->row_<row){
            return;
        }
        if(mark->row_-row<erased){
            mark.reset();
        }
        else{
            mark->row_=mark->row_-erased+added;
        }
    }
    //【ADV】恰好替换历史记录中的行段，批量撤销结束后才修正光标
    void Editor::Undo(size_t count,bool redo){
        //【ADV】无历史时仍用实际列更新期望列
        Position pos=Cursor();
        while(count--&&(redo?applied_<history_.size():applied_>0)){
            //【ADV】这一步经过的历史节点
            const Change& change=history_[redo?applied_++:--applied_];
            //【ADV】当前文本中要移除的片段
            const Snapshot& src=redo?change.before:change.after;
            //【ADV】将要恢复的片段
            const Snapshot& dst=redo?change.after:change.before;
            //【ADV】只替换公共前后缀之间的部分
            auto& lines=buffer_.lines_;
            //【ADV】删除后的插入点
            auto it=lines.erase(lines.begin()+change.row,lines.begin()+change.row+src.lines.size());
            lines.insert(it,dst.lines.begin(),dst.lines.end());
            buffer_.version_=dst.version;
            buffer_.newline_=dst.newline;
            //【ADV】逐个比较当前标记与当时的标记，不能用旧快照擦掉事后设置的新位置
            for(size_t i=0;i<marks_.size();i++){
                //【ADV】当前字母对应的最新位置
                auto& mark=marks_[i];
                //【ADV】当初离开这一版本时的标记
                const auto& previous=src.marks[i];
                if(!mark||(previous&&mark->row_==previous->row_&&mark->column_==previous->column_)){
                    mark=dst.marks[i];
                }
                else if(redo){
                    //【ADV】重做时按原次序移动新增标记
                    for(const auto& edit:change.edits){
                        AdjustMark(mark,edit.row,edit.erased,edit.added);
                    }
                }
                else{
                    //【ADV】撤销时倒序交换插入与删除的行数
                    for(auto it=change.edits.rbegin();it!=change.edits.rend();it++){
                        AdjustMark(mark,it->row,it->added,it->erased);
                    }
                }
            }
            pos=change.cursor;
        }
        Place(pos);
    }
    //【ADV】交换快照和目标行，即使光标已经移动到别处也恢复原来的行
    void Editor::RestoreLine(){
        //【ADV】执行前光标用于下次切换
        Position pos=Cursor();
        if(!saved_line_||saved_line_->cursor.row_>=buffer_.GetLineCount()){
            Place(pos);
            return;
        }
        //【ADV】本次恢复使用的列
        Position target=saved_line_->cursor;
        Begin(pos);
        if(pos.row_==target.row_){
            saved_line_->cursor=pos;
        }
        std::swap(saved_line_->text,buffer_.lines_[target.row_]);
        buffer_.Touch();
        Place(target);
        Commit();
    }
    //【ADV】删除的行上的标记失效，后面的标记随整行插入和删除平移
    void Editor::MoveMarks(size_t row,size_t erased,size_t added){
        if(!erased&&!added){
            return;
        }
        pending_.edits.push_back({row,erased,added});
        //【ADV】逐一检查已经设置的局部标记
        for(auto& mark:marks_){
            AdjustMark(mark,row,erased,added);
        }
    }
}
