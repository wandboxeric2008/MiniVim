#include"Editor.hpp"
#include<exception>
#include<filesystem>
#include<iostream>

//接收至多一个文件路径，运行编辑器并报告未在内部处理的异常
int main(int argc,char* argv[]){
    if(argc>2){
        std::cerr<<"MiniVim: too many arguments\n";
        return 1;
    }
    //没有路径参数时新建未命名的缓冲区
    const std::filesystem::path path=argc==2?argv[1]:"";
    try{
        //局部对象离开作用域时会恢复终端设置
        sjtu::Editor editor(path);
        editor.Run();
    }
    //捕获构造或运行期间的异常，将诊断信息写到标准错误流
    catch(const std::exception& error){
        std::cerr<<"MiniVim: "<<error.what()<<'\n';
        return 1;
    }
    return 0;
}
