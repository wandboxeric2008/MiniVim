#include"Buffer.hpp"
#include"TextLayout.hpp"
#include<fstream>
#include<algorithm>

namespace sjtu{
    //【ADV】保留文件末尾是否有换行的信息，空文件仍给光标留一个位置
    Buffer::Buffer(const std::filesystem::path& path):path_(path){
        //【ADV】按行读取的文件流
        std::ifstream input(path);
        //【ADV】本次读取的正文，不含换行
        std::string line;
        while(std::getline(input,line)){
            lines_.push_back(line);
            newline_=!input.eof();
        }
        if(input.bad()||(!input.is_open()&&!path.empty()&&std::filesystem::exists(path))){
            throw std::runtime_error("无法读取文件");
        }
        if(lines_.empty()){
            lines_.emplace_back();
        }
    }
    //【ADV】从已有各行构造缓冲区，空数组和仅有一个空行的数组分别处理
    Buffer::Buffer(std::vector<std::string> lines,std::filesystem::path path):lines_(std::move(lines)),path_(std::move(path)){
        newline_=!lines_.empty();
        if(lines_.empty()){
            lines_.emplace_back();
        }
    }
    //返回正文行数，空文件的占位行也计入
    size_t Buffer::GetLineCount() const{
        return lines_.size();
    }
    //按零基行号取正文，越界时返回长期有效的空串
    const std::string& Buffer::GetLineAt(size_t row) const{
        //【ADV】越界时不能返回临时对象的引用
        static const std::string empty;
        return row<lines_.size()?lines_[row]:empty;
    }
    //只显示文件名，尚未命名时显示占位提示
    std::string Buffer::GetDisplayName() const{
        return path_.empty()?"[No Name]":path_.filename().string();
    }
    //【ADV】按历史节点判断是否修改，内容相同的两次修改也能区分
    bool Buffer::IsModified() const{
        return version_!=saved_;
    }
    //【ADV】记录一次有效编辑，整行删空文件时不额外保存换行
    void Buffer::Touch(bool newline){
        newline_=newline;
        version_=++serial_;
    }
    //【ADV】删除一整行，最后一行被删后留下占位行
    void Buffer::EraseLine(size_t row){
        if(row<lines_.size()){
            lines_.erase(lines_.begin()+row);
            Touch(!lines_.empty());
            if(lines_.empty()){
                lines_.emplace_back();
            }
        }
    }
    //【ADV】在字节下标处插入一个字符
    void Buffer::InsertCharacter(size_t row,size_t column,char value){
        ReplaceChars(row,column,0,std::string(1,value));
    }
    //【ADV】删除给定字节位置的字符，行末插入点没有字符可删
    void Buffer::EraseCharacter(size_t row,size_t column){
        EraseChars(row,column,1);
    }
    //【ADV】删除同一行内至多指定个数的字符
    void Buffer::EraseChars(size_t row,size_t column,size_t count){
        ReplaceChars(row,column,count,"");
    }
    //【ADV】用新串替换行内片段，允许在末尾追加
    void Buffer::ReplaceChars(size_t row,size_t column,size_t count,const std::string& text){
        if(row<lines_.size()&&column<=lines_[row].size()&&(!text.empty()||(count&&column<lines_[row].size()))){
            lines_[row].replace(column,count,text);
            Touch();
        }
    }
    //【ADV】将显示列换成字节下标，把插入点及其右侧移到下一行
    void Buffer::SplitLine(size_t row,size_t column){
        if(row<lines_.size()){
            //【ADV】制表符只占一个字节
            size_t index=RenderColumnToBufferColumn(lines_[row],column);
            //【ADV】插入新行前先保存后半段
            std::string suffix=lines_[row].substr(index);
            lines_[row].resize(index);
            lines_.insert(lines_.begin()+row+1,std::move(suffix));
            Touch();
        }
    }
    //【ADV】直接拼接下一行，退格合并时保留原有空白
    void Buffer::JoinLine(size_t row){
        if(row<lines_.size()-1){
            lines_[row]+=lines_[row+1];
            EraseLine(row+1);
        }
    }
    //【ADV】保存到当前路径，未命名时由写入函数报告失败
    void Buffer::Save(){
        SaveAs(path_);
    }
    //【ADV】首次保存确定文件名，另存副本时保留原文件的保存节点
    void Buffer::SaveAs(const std::filesystem::path& path){
        WriteTo(path);
        if(path_.empty()){
            path_=path;
        }
        if(path==path_||(std::filesystem::exists(path_)&&std::filesystem::equivalent(path,path_))){
            saved_=version_;
        }
    }
    //【ADV】写入时区分零字节文件与一个空行，关闭失败也不能标记为已保存
    void Buffer::WriteTo(const std::filesystem::path& path) const{
        //【ADV】写入失败时抛出异常供命令行处理
        std::ofstream output;
        output.exceptions(std::ios::failbit|std::ios::badbit);
        output.open(path);
        //【ADV】依次写出第i行
        for(size_t i=0;i<lines_.size();i++){
            output<<lines_[i];
            if(i+1<lines_.size()||newline_){
                output<<'\n';
            }
        }
        output.close();
    }
}
