#include"Editor.hpp"
#include<algorithm>

namespace sjtu{
    //【ADV】进入插入模式时允许停在最后一个字符之后
    void Editor::EnterInsert(Position pos){
        mode_=Mode::Insert;
        Place(pos);
    }
    //【ADV】决定进入位置，开行命令只在第一次进入时创建新行
    void Editor::StartInsert(char key){
        //【ADV】开行时用原位置作为恢复坐标
        Position pos=Cursor();
        //【ADV】进入前的当前行
        const auto& line=Line(pos.row_);
        if(key=='a'&&!line.empty()){
            pos.column_++;
        }
        else if(key=='A'){
            pos.column_=line.size();
        }
        else if(key=='I'){
            pos.column_=line.find_first_not_of(" \t");
            if(pos.column_==std::string::npos){
                pos.column_=0;
            }
        }
        Begin(pos);
        if(key=='o'||key=='O'){
            pos.row_+=key=='o';
            pos.column_=0;
            buffer_.lines_.insert(buffer_.lines_.begin()+pos.row_,"");
            MoveMarks(pos.row_,0,1);
            buffer_.Touch();
        }
        EnterInsert(pos);
    }
    //【ADV】返回本次按键是否产生有效操作，供带次数的插入回放
    bool Editor::InsertKey(KeyEvent key){
        //【ADV】插入点使用字节下标
        Position pos=Cursor();
        if(key.code_==KeyCode::Enter){
            buffer_.SplitLine(pos.row_,window_.GetCursor().column_);
            //【ADV】在行首换行相当于在原行上方插入整行，标记跟随原行
            MoveMarks(pos.column_?pos.row_+1:pos.row_,0,1);
            pos.row_++;
            pos.column_=0;
        }
        else if(key.code_==KeyCode::Backspace){
            if(pos.column_){
                buffer_.EraseCharacter(pos.row_,--pos.column_);
            }
            else if(pos.row_){
                //【ADV】前一行为空时合并只移除前面的空行，保留正文行上的标记
                MoveMarks(Line(pos.row_-1).empty()?pos.row_-1:pos.row_,1,0);
                pos.column_=Line(--pos.row_).size();
                buffer_.JoinLine(pos.row_);
            }
            else{
                return false;
            }
        }
        else if(key.code_==KeyCode::Delete){
            if(pos.column_<Line(pos.row_).size()){
                buffer_.EraseCharacter(pos.row_,pos.column_);
            }
            else if(pos.row_+1<buffer_.GetLineCount()){
                //【ADV】在空行上向后删除时，下一行的标记随原文上移
                MoveMarks(Line(pos.row_).empty()?pos.row_:pos.row_+1,1,0);
                buffer_.JoinLine(pos.row_);
            }
            else{
                return false;
            }
        }
        else if(key.code_==KeyCode::Character&&(Printable(key.value_)||key.value_=='\t')){
            buffer_.InsertCharacter(pos.row_,pos.column_++,key.value_);
        }
        else{
            return false;
        }
        Place(pos);
        return true;
    }
    //【ADV】先重放有效按键再左移一次，修改命令的次数只作用于原范围
    void Editor::LeaveInsert(){
        //【ADV】进入本次插入的命令
        const auto& action=current_.action;
        if(!action.op_&&In(action.key_,"iIaAoO")&&!current_.keys.empty()){
            //【ADV】全是普通字符时可以把重复内容一次性插入
            std::string unit;
            //【ADV】检查是否有依赖当前位置的退格、换行或删除
            for(auto key:current_.keys){
                if(key.code_!=KeyCode::Character){
                    break;
                }
                unit+=key.value_;
            }
            if(action.count_>1&&unit.size()==current_.keys.size()){
                //【ADV】首次输入结束后的插入点
                Position at=Cursor();
                //【ADV】只拼接剩余次数，不重复进入插入模式
                std::string extra;
                extra.reserve(unit.size()*(action.count_-1));
                //【ADV】从第二份开始依次追加
                for(size_t i=1;i<action.count_;i++){
                    extra+=unit;
                }
                buffer_.ReplaceChars(at.row_,at.column_,0,extra);
                Place({at.row_,at.column_+extra.size()});
            }
            else{
                //【ADV】首次输入已经执行，从第二次开始
                for(size_t i=1;i<action.count_;i++){
                    //【ADV】整轮无效时继续重复也不会改变结果
                    bool changed=false;
                    //【ADV】按原次序执行每个有效按键
                    for(auto key:current_.keys){
                        changed|=InsertKey(key);
                    }
                    if(!changed){
                        break;
                    }
                }
            }
        }
        //【ADV】退出时不越过行首
        Position pos=Cursor();
        if(pos.column_){
            pos.column_--;
        }
        mode_=Mode::Normal;
        Place(pos);
        Commit();
    }
    //【ADV】退出键结束整个编辑单元，其余按键仅记录有效操作
    void Editor::HandleInsert(KeyEvent key){
        if(key.code_==KeyCode::Escape){
            LeaveInsert();
        }
        else if(InsertKey(key)){
            current_.keys.push_back(key);
        }
    }
}
