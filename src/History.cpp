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
        //【ADV】跳过相同前缀后首个发生变化的行
        size_t& start=pending_.row;
        while(start<old.size()&&start<now.size()&&old[start]==now[start]){
            start++;
        }
        //【ADV】两边相同且不与前缀重叠的尾部行数
        size_t tail=0;
        while(tail+start<old.size()&&tail+start<now.size()&&old[old.size()-1-tail]==now[now.size()-1-tail]){
            tail++;
        }
        if(old.size()!=now.size()){
            saved_line_.reset();
        }
        else if(current_.action.key_!='U'){
            //【ADV】用第一处实际修改所在行建立行快照
            Position pos=pending_.cursor;
            if(start<old.size()){
                pos.row_=start;
            }
            if(pos.row_<old.size()&&(!saved_line_||saved_line_->cursor.row_!=pos.row_)){
                saved_line_=SavedLine{pos,old[pos.row_]};
            }
        }
        pending_.after={{now.begin()+start,now.end()-tail},marks_,buffer_.version_,buffer_.newline_};
        old=std::vector<std::string>(old.begin()+start,old.end()-tail);
        history_.resize(applied_);
        history_.push_back(std::move(pending_));
        applied_++;
        pending_={};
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
            marks_=dst.marks;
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
        //【ADV】逐一检查已经设置的局部标记
        for(auto& mark:marks_){
            if(mark&&mark->row_>=row){
                if(mark->row_<row+erased){
                    mark.reset();
                }
                else{
                    mark->row_=mark->row_-erased+added;
                }
            }
        }
    }
}
