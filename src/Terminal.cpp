#include"Terminal.hpp"
#include<cerrno>
#include<cstdio>
#include<stdexcept>
#include<system_error>
#include<poll.h>
#include<sys/ioctl.h>
#include<unistd.h>

namespace sjtu{
    namespace{
        //把系统错误编号和操作名包装成异常
        void ThrowSystemError(const char* operation){
            throw std::system_error(errno,std::generic_category(),operation);
        }
    }
    //保存原有终端设置，关闭回显和行缓冲，设置读取超时
    Terminal::Terminal(){
        if(::tcgetattr(STDIN_FILENO,&original_)==-1){
            ThrowSystemError("tcgetattr");
        }
        //保留一份可以单独修改的设置副本
        termios raw=original_;
        //关闭输入转换及软件流量控制所用的标志
        tcflag_t inputFlags=BRKINT|ICRNL|INPCK|ISTRIP|IXON;
        //关闭输出后处理所用的标志
        tcflag_t outputFlags=OPOST;
        //关闭回显、行缓冲和信号处理所用的标志
        tcflag_t localFlags=ECHO|ICANON|IEXTEN|ISIG;
        raw.c_iflag&=~inputFlags;
        raw.c_oflag&=~outputFlags;
        raw.c_cflag|=CS8;
        raw.c_lflag&=~localFlags;
        raw.c_cc[VMIN]=0;
        raw.c_cc[VTIME]=1;
        if(::tcsetattr(STDIN_FILENO,TCSAFLUSH,&raw)==-1){
            ThrowSystemError("tcsetattr");
        }
    }
    //退出时恢复进入编辑器前的终端状态
    Terminal::~Terminal() noexcept{
        ::tcsetattr(STDIN_FILENO,TCSAFLUSH,&original_);
    }
    //把字节序列解释成一个按键，单独的退出键通过超时判断
    KeyEvent Terminal::ReadKey(){
        //按键的首字节
        auto first=ReadByte();
        switch(first){
            case '\r':
            case '\n':
                return {KeyCode::Enter,0};
            case 0x7FU:
            case '\b':
                return {KeyCode::Backspace,0};
            case 0x1BU:
                break;
            default:
                return KeyEvent::Character(first);
        }
        //转义序列的引导字符
        auto second=TryReadByte();
        if(!second.has_value()){
            return {KeyCode::Escape,0};
        }
        //用于确定具体按键的字节
        auto third=TryReadByte();
        if(!third.has_value()){
            return {KeyCode::Escape,0};
        }
        if(*second=='['){
            if(*third>='0'&&*third<='9'){
                //数字形式的特殊按键应以波浪号结束
                auto fourth=TryReadByte();
                if(!fourth.has_value()||*fourth!='~'){
                    return {KeyCode::Escape,0};
                }
                switch(*third){
                    case '1':
                    case '7':
                        return {KeyCode::Home,0};
                    case '3':
                        return {KeyCode::Delete,0};
                    case '4':
                    case '8':
                        return {KeyCode::End,0};
                    case '5':
                        return {KeyCode::PageUp,0};
                    case '6':
                        return {KeyCode::PageDown,0};
                    default:
                        return {KeyCode::Escape,0};
                }
            }
            switch(*third){
                case 'A':
                    return {KeyCode::ArrowUp,0};
                case 'B':
                    return {KeyCode::ArrowDown,0};
                case 'C':
                    return {KeyCode::ArrowRight,0};
                case 'D':
                    return {KeyCode::ArrowLeft,0};
                case 'H':
                    return {KeyCode::Home,0};
                case 'F':
                    return {KeyCode::End,0};
                default:
                    return {KeyCode::Escape,0};
            }
        }
        if(*second=='O'){
            if(*third=='H'){
                return {KeyCode::Home,0};
            }
            if(*third=='F'){
                return {KeyCode::End,0};
            }
        }
        return {KeyCode::Escape,0};
    }
    //先查询终端尺寸，失败时移动到右下角测量
    ScreenSize Terminal::GetScreenSize(){
        //系统返回的窗口行列数
        winsize size{};
        if(::ioctl(STDOUT_FILENO,TIOCGWINSZ,&size)==0&&size.ws_row>0&&size.ws_col>0){
            return {static_cast<size_t>(size.ws_row),static_cast<size_t>(size.ws_col)};
        }
        WriteOutput("\x1b[999C\x1b[999B");
        return QueryCursorPosition();
    }
    //循环处理部分写入，被信号中断时继续尝试
    void Terminal::WriteOutput(std::string_view output){
        //已经成功写出的字节数
        size_t written=0;
        while(written<output.size()){
            //本次写出的字节数，负值表示失败
            const auto result=::write(STDOUT_FILENO,output.data()+written,output.size()-written);
            if(result>0){
                written+=static_cast<std::size_t>(result);
                continue;
            }
            if(result==-1&&errno==EINTR){
                continue;
            }
            ThrowSystemError("write");
        }
    }
    //清除整屏并将光标移到第一行第一列
    void Terminal::ClearScreen(){
        WriteOutput("\x1b[2J\x1b[H");
    }
    //等待并读取单个字节，忽略超时和信号中断
    char Terminal::ReadByte(){
        while(true){
            //保存读到的一个字节
            char value=0;
            //系统实际读到的字节数
            const auto result=::read(STDIN_FILENO,&value,1);
            if(result==1){
                return value;
            }
            if(result==-1&&errno!=EAGAIN&&errno!=EINTR){
                ThrowSystemError("read");
            }
        }
    }
    //短暂等待后续字节，用于区分退出键和多字节按键
    std::optional<char>Terminal::TryReadByte(){
        while(true){
            //监听标准输入是否有数据可读
            pollfd fd{STDIN_FILENO,POLLIN,0};
            //就绪的描述符数量，零表示超时
            const auto ready=::poll(&fd,1,10);
            if(ready==0){
                return std::nullopt;
            }
            if(ready==-1){
                if(errno==EINTR){
                    continue;
                }
                ThrowSystemError("poll");
            }
            //当前读到的后续字节
            char value;
            //本次读取的字节数，零表示没有数据
            const auto result=::read(STDIN_FILENO,&value,1);
            if(result==1){
                return value;
            }
            if(result==0||(result==-1&&errno==EAGAIN)){
                return std::nullopt;
            }
            if(result==-1&&errno==EINTR){
                continue;
            }
            ThrowSystemError("read");
        }
    }
    //请求终端报告光标位置并检查回复格式
    ScreenSize Terminal::QueryCursorPosition(){
        WriteOutput("\x1b[6n");
        //保存终端应答，预留字符串结束符的位置
        char response[32];
        //已经收集到的回复长度
        size_t length=0;
        while(length+1<sizeof(response)){
            //本次等待得到的可选字节
            const auto byte=TryReadByte();
            if(!byte.has_value()){
                break;
            }
            response[length]=*byte;
            if(response[length]=='R'){
                ++length;
                break;
            }
            ++length;
        }
        response[length]='\0';
        //从回复中解析出的行号
        int rows=0;
        //从回复中解析出的列号
        int columns=0;
        if(length<4||response[0]!='\x1b'||response[1]!='['||std::sscanf(response+2,"%d;%d",&rows,&columns)!=2
            ||rows<=0||columns<=0){
            throw std::runtime_error("cannot determine terminal size");
        }
        return {static_cast<size_t>(rows),static_cast<size_t>(columns)};
    }
}
