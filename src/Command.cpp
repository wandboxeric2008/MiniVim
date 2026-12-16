#include "Command.hpp"

//【ADV】
namespace{
    constexpr size_t kCountMax=1000000;//【ADV】命令计数的上限
    constexpr size_t kLastLine=-1;//【ADV】用来弄到末行
}


namespace sjtu {
EditorAction NormalModeParser::Feed(KeyEvent key) {
    //根据传入的key生成Action,在Basic部分中你应该直接调用GenerateMotion
    if (key.code_ == KeyCode::Escape||key.code_!=KeyCode::Character) {
        
        //【ADV】
        count_=0,counting=false,pending_='0';
        
        return {};
    }

    const char value=key.value_;
    if(pending_=='r'){
        pending_='0';
        const size_t count=TakeCount();
        if(((int)value>' '&&(int)value<='~')||value=='\t'){
            return {ActionKind::ReplaceChar,std::nullopt,count,value};
        }
        return {};
    }
    if(pending_=='g'){
        if(value=='g'){
            return NormalModeParser::GenerateMotion(Motion::FileStart,TakeCount());
        }
        TakeCount();//【ADV】如果不是gg，命令作废，仍需清空count_
        return {};
    }

    //【ADV】
    if((int)value>=(int)'1'&&(int)value<=(int)'9'||value=='0'&&counting){
        if(!counting){
            counting=true;
        }
        int digit=(int)value-(int)'0';
        if(count_>(kCountMax-digit)/10){//【ADV】溢出则取命令计数的上限
            count_=kCountMax;
        }
        else{
            count_=count_*10+digit;
        }
        return {};//【ADV】仅有命令计数尚未构成一条完整命令
    }
    
    if (key.code_ == KeyCode::Character) {
        auto value = key.value_;
        switch (value) {
            case 'h':{
                return NormalModeParser::GenerateMotion(Motion::Left,TakeCount());
            }
            case 'j':{
                return NormalModeParser::GenerateMotion(Motion::Down,TakeCount());
            }
            case 'k':{
                return NormalModeParser::GenerateMotion(Motion::Up,TakeCount());
            }
            case 'l':{
                return NormalModeParser::GenerateMotion(Motion::Right,TakeCount());
            }
            case 'i':{
                return {ActionKind::InsertBefore,std::nullopt,TakeCount()};
            }
            case 'a':{
                return {ActionKind::InsertAfter,std::nullopt,TakeCount()};
            }
            case ':':{
                return NormalModeParser::GenerateCommand(ActionKind::EnterCommandLine);
            }
            case '0':{
                return NormalModeParser::GenerateMotion(Motion::LineStart,TakeCount());
            }
            case '$':{
                return NormalModeParser::GenerateMotion(Motion::LineEnd,TakeCount());
            }
            case '^':{
                return NormalModeParser::GenerateMotion(Motion::FirstNonBlank,TakeCount());
            }
            case 'g':{
                pending_='g';
                return {};
            }
            case 'G':{
                return NormalModeParser::GenerateMotion(Motion::FileEnd,counting?TakeCount():kLastLine);
            }
            case 'x':{
                return {ActionKind::DeleteChar,std::nullopt,TakeCount()};
            }
            case 'X':{
                return {ActionKind::DeleteCharBefore,std::nullopt,TakeCount()};
            }
            case '~':{
                return {ActionKind::ToggleCase,std::nullopt,TakeCount()};
            }
            case 'r':{
                pending_='r';
                return {};
            }
            case 'J':{
                return {ActionKind::JoinLines,std::nullopt,TakeCount()};
            }
            default:{
                TakeCount();
                return{ActionKind::None};
            }
        }
        return {};
    }

    //switch (key.code_) {
    //case KeyCode::ArrowLeft:
        //return GenerateMotion(Motion::Left);
    //case KeyCode::ArrowRight:
        //return GenerateMotion(Motion::Right);
    //case KeyCode::ArrowUp:
        //return GenerateMotion(Motion::Up);
    //case KeyCode::ArrowDown:
        //return GenerateMotion(Motion::Down);
    //default:
        //return {};
    //}
    //虽然不要求这些按键,但是我们给你的Terminal.hpp可以处理这些你键盘上的特殊按键并把他们放在了keycode里
    //在Vim中,它们对应着hjkl.

    return {};
}


EditorAction NormalModeParser::GenerateMotion(Motion motion,size_t count) {
    return {ActionKind::Move, motion,count};
}

EditorAction NormalModeParser::GenerateCommand(ActionKind kind) {
    return {kind, std::nullopt};
}

size_t NormalModeParser::TakeCount(){
    size_t count=counting?count_:1;
    count_=0,counting=false,pending_='0';
    return count;
}

} // namespace sjtu
