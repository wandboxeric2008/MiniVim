#include"Editor.hpp"
#include<sstream>

namespace sjtu{
    //【ADV】命令和查找共用输入框，取消查找时保留上一次搜索方向
    void Editor::HandleCommandLine(KeyEvent key){
        if(key.code_==KeyCode::Escape){
            mode_=previous_;
            command_.clear();
        }
        else if(key.code_==KeyCode::Enter){
            mode_=previous_;
            if(prompt_==':'){
                if(Visual()){
                    LeaveVisual();
                }
                ExecuteCommandLine();
            }
            else{
                if(!command_.empty()){
                    pattern_=command_;
                }
                backward_=prompt_=='?';
                current_.pattern=pattern_;
                Move(current_.action);
            }
            command_.clear();
        }
        else if(key.code_==KeyCode::Backspace||key.code_==KeyCode::Delete){
            //【ADV】查找只读取可打印字符，退格和删除只编辑冒号命令
            if(prompt_==':'&&!command_.empty()){
                command_.pop_back();
            }
        }
        else if(key.code_==KeyCode::Character&&Printable(key.value_)){
            command_+=key.value_;
        }
    }
    //【ADV】解析命令缩写、强制标志和参数，只有成功写入后才允许保存退出
    void Editor::ExecuteCommandLine(){
        //【ADV】按空白拆开命令名和参数
        std::istringstream input(command_);
        //【ADV】去掉强制标志后的指令名
        std::string name;
        //【ADV】文件名或行号选项
        std::string arg;
        //【ADV】检查是否多传了参数
        std::string extra;
        if(!(input>>name)){
            return;
        }
        input>>arg;
        if(input>>extra){
            return;
        }
        if(name=="set"){
            if(arg=="nu"||arg=="number"||arg=="nonu"||arg=="nonumber"){
                number_=arg=="nu"||arg=="number";
            }
            if(arg=="rnu"||arg=="relativenumber"||arg=="nornu"||arg=="norelativenumber"){
                relative_=arg[0]=='r';
            }
            return;
        }
        //【ADV】允许直接放弃未保存修改
        bool force=name.back()=='!';
        if(force){
            name.pop_back();
        }
        if(name.empty()){
            return;
        }
        try{
            if(name=="wq"||std::string("write").find(name)==0){
                if(arg.empty()){
                    buffer_.Save();
                }
                else{
                    buffer_.SaveAs(arg);
                }
                FinishGroup();
                running_=name!="wq";
            }
            else if(force||!buffer_.IsModified()){
                if(std::string("quit").find(name)==0&&arg.empty()){
                    running_=false;
                }
                else if(std::string("edit").find(name)==0){
                    //【ADV】省略参数则重读当前文件
                    std::filesystem::path path=arg.empty()?buffer_.path_:std::filesystem::path(arg);
                    if(path.empty()||std::filesystem::is_directory(path)){
                        return;
                    }
                    buffer_=Buffer(path);
                    history_.clear();
                    applied_=0;
                    group_.reset();
                    saved_line_.reset();
                    marks_={};
                    selection_={};
                    window_={};
                }
            }
        }
        //【ADV】读写失败时保留当前正文并继续运行
        catch(const std::exception& error){
            message_=error.what();
        }
    }
}
