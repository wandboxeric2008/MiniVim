#include"Editor.hpp"
#include<algorithm>

namespace sjtu{
    //【ADV】先按次数拼接寄存器，再一次性插入，避免多次改变光标
    void Editor::Put(EditorAction action){
        //【ADV】本次读取的寄存器
        const Register& value=action.reg_?registers_[action.reg_-'a']:unnamed_;
        if(value.text.empty()){
            return;
        }
        //【ADV】粘贴前的光标
        Position pos=Cursor();
        Begin(pos);
        //【ADV】重复后的完整文本
        std::string text;
        //【ADV】每份整行文本已经带有换行
        for(size_t i=0;i<action.count_;i++){
            text+=value.text;
        }
        //【ADV】按换行拆分的各行
        std::vector<std::string> rows;
        //【ADV】下一段文本的起点
        size_t start=0;
        //【ADV】每个换行结束一条完整行
        for(size_t i=0;i<text.size();i++){
            if(text[i]=='\n'){
                rows.push_back(text.substr(start,i-start));
                start=i+1;
            }
        }
        //【ADV】粘贴操作直接修改的正文
        auto& lines=buffer_.lines_;
        if(value.line){
            pos.row_+=action.key_=='p';
            lines.insert(lines.begin()+pos.row_,rows.begin(),rows.end());
            MoveMarks(pos.row_,0,rows.size());
            First(pos.row_);
        }
        else{
            pos.column_+=action.key_=='p'&&!lines[pos.row_].empty();
            rows.push_back(text.substr(start));
            rows.front().insert(0,lines[pos.row_].substr(0,pos.column_));
            //【ADV】接回后缀之前记录最后一个插入位置
            size_t end=rows.back().size();
            rows.back()+=lines[pos.row_].substr(pos.column_);
            lines[pos.row_]=std::move(rows.front());
            lines.insert(lines.begin()+pos.row_+1,rows.begin()+1,rows.end());
            MoveMarks(pos.row_+1,0,rows.size()-1);
            Place({pos.row_+rows.size()-1,end?end-1:0});
        }
        buffer_.Touch();
        Commit();
    }
    //【ADV】停止录制时同时生成可粘贴的文本，特殊键另由按键数组精确保存
    void Editor::StopRecording(){
        //【ADV】录制结果在停止时才覆盖目标寄存器
        Register value;
        value.keys=std::move(recorded_);
        //【ADV】将非字符按键还原成对应字节
        for(auto key:value.keys){
            if(key.code_==KeyCode::Character){
                value.text+=key.value_;
            }
            else if(key.code_==KeyCode::Enter){
                value.text+='\n';
            }
            else if(key.code_==KeyCode::Backspace){
                value.text+='\b';
            }
            else if(key.code_==KeyCode::Escape){
                value.text+='\x1b';
            }
            else if(key.code_==KeyCode::Delete){
                value.text+='\x7f';
            }
        }
        registers_[recording_-'a']=std::move(value);
        last_macro_=recording_;
        recording_=0;
    }
    //【ADV】播放前复制寄存器，防止宏运行期间覆盖自身，递归引用时停止展开
    void Editor::Play(char reg,size_t count){
        if(reg<'a'||reg>'z'||playing_[reg-'a']){
            return;
        }
        //【ADV】指定名称对应的按键或文本
        const auto& value=registers_[reg-'a'];
        //【ADV】本次回放使用独立副本
        auto keys=value.keys;
        if(keys.empty()){
            //【ADV】复制的普通文本也能当作命令执行
            for(char ch:value.text){
                //【ADV】默认按普通字符解释
                KeyEvent key=KeyEvent::Character(ch);
                if(ch=='\n'||ch=='\r'){
                    key={KeyCode::Enter};
                }
                else if(ch=='\x1b'){
                    key={KeyCode::Escape};
                }
                keys.push_back(key);
            }
        }
        if(keys.empty()){
            return;
        }
        playing_[reg-'a']=true;
        depth_++;
        //【ADV】本次回放开始前已经应用的历史记录数
        size_t base=applied_;
        //【ADV】撤销、保存或换文件后不能合并原来的记录
        size_t boundary=boundary_;
        //【ADV】合并时恢复到宏运行前
        Snapshot before{buffer_.lines_,marks_,buffer_.version_,buffer_.newline_};
        while(count--&&running_){
            //【ADV】回放按键不再录入外层宏
            for(auto key:keys){
                ProcessKey(key);
                if(!running_){
                    break;
                }
            }
        }
        if(boundary==boundary_&&applied_>base+1&&mode_==Mode::Normal){
            pending_.before=std::move(before);
            pending_.cursor=history_[base].cursor;
            pending_.row=0;
            applied_=base;
            //【ADV】合并历史不应改变点命令的内容
            Repeat last=repeat_;
            Commit();
            repeat_=std::move(last);
        }
        depth_--;
        playing_[reg-'a']=false;
    }
    //【ADV】点命令复用完整操作，显式次数覆盖原次数，选区从当前光标重建
    void Editor::RepeatLast(EditorAction action){
        //【ADV】执行中可能更新重复记录，先复制一份
        Repeat last=repeat_;
        if(last.action.kind_==ActionKind::None){
            return;
        }
        if(action.counted_){
            last.action.count_=action.count_;
            last.action.counted_=true;
        }
        if(action.reg_){
            last.action.reg_=action.reg_;
        }
        if(last.selection.rows){
            Select(last.selection,action.count_);
        }
        if(!last.pattern.empty()){
            pattern_=last.pattern;
            backward_=last.action.key_=='?';
            current_=last;
            current_.keys.clear();
            Move(last.action);
        }
        else{
            Execute(last.action);
        }
        if(mode_==Mode::Insert){
            //【ADV】在新的插入点执行原先有效的插入按键
            for(auto key:last.keys){
                HandleInsert(key);
            }
            LeaveInsert();
        }
    }
}
