#include"Command.hpp"
#include<algorithm>

namespace sjtu{
    //【ADV】没有数字、操作符、寄存器或双键前缀时才算空闲
    bool NormalModeParser::Idle() const{
        return !count_&&!pending_&&!action_.op_&&!action_.reg_;
    }
    //【ADV】沿用普通模式的单参数入口
    EditorAction NormalModeParser::Feed(KeyEvent key){
        return Feed(key,false);
    }
    //【ADV】先识别参数，再读数字，避免把r0的零当成行首或次数
    EditorAction NormalModeParser::Feed(KeyEvent key,bool visual){
        //【ADV】课程规定的次数上限
        constexpr size_t limit=1000000;
        //【ADV】退格在移动时等价于向左
        char ch=key.code_==KeyCode::Backspace?'h':key.value_;
        if(key.code_!=KeyCode::Character&&(key.code_!=KeyCode::Backspace||pending_)){
            *this={};
            return {};
        }
        if(pending_=='"'){
            pending_=0;
            if(ch>='a'&&ch<='z'){
                action_.reg_=ch;
            }
            else{
                *this={};
            }
            return {};
        }
        if(!pending_){
            if(ch>='0'&&ch<='9'&&(count_||ch!='0')){
                //【ADV】刚读到的个位数
                size_t digit=ch-'0';
                count_=count_>(limit-digit)/10?limit:count_*10+digit;
                action_.counted_=true;
                return {};
            }
            if(ch=='"'&&!action_.op_){
                pending_=ch;
                return {};
            }
            if(!visual&&!action_.op_&&std::string("dcy<>").find(ch)!=std::string::npos){
                action_.op_=ch;
                action_.count_=std::max<size_t>(1,count_);
                count_=0;
                return {};
            }
            if(ch=='g'||ch=='`'||ch=='\''||((visual||action_.op_)&&(ch=='i'||ch=='a'))||
                (!action_.op_&&std::string("rzmq@").find(ch)!=std::string::npos)){
                pending_=ch;
                return {};
            }
        }
        //【ADV】返回前先复制，否则清空状态会丢失参数
        EditorAction result=action_;
        //【ADV】操作符右侧的次数
        size_t factor=std::max<size_t>(1,count_);
        result.count_=result.count_>limit/factor?limit:result.count_*factor;
        result.kind_=ActionKind::Command;
        result.key_=ch;
        if(pending_&&std::string("rmq@`'").find(pending_)!=std::string::npos){
            result.key_=pending_;
            result.argument_=ch;
        }
        else{
            result.prefix_=pending_;
        }
        *this={};
        if(result.prefix_=='g'&&ch!='g'&&ch!='e'&&ch!='E'){
            return {};
        }
        if(!result.prefix_||result.prefix_=='g'){
            //【ADV】顺序与移动枚举一一对应
            const std::string keys="hjkl0^$gG";
            //【ADV】对应窗口移动的编号
            size_t index=keys.find(result.key_);
            if(index!=std::string::npos){
                result.motion_=static_cast<Motion>(index);
                result.kind_=ActionKind::Move;
            }
            else if(result.key_=='i'){
                result.kind_=ActionKind::InsertBefore;
            }
            else if(result.key_=='a'){
                result.kind_=ActionKind::InsertAfter;
            }
            else if(result.key_==':'){
                result.kind_=ActionKind::EnterCommandLine;
            }
        }
        return result;
    }
}
