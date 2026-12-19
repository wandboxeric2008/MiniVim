#ifndef MINIVIM_BUFFER_HPP
#define MINIVIM_BUFFER_HPP

#include<filesystem>
#include<vector>
#include<string>

namespace sjtu{
    //【ADV】保存不含换行符的各行，负责字符编辑和文件读写
    class Buffer{
        public:
            //【ADV】从路径加载正文并保留末尾换行状态，无路径时新建空文件
            explicit Buffer(const std::filesystem::path& path={});
            //【ADV】从各行内容建立缓冲区，空数组和只包含一个空行的数组分别处理
            explicit Buffer(std::vector<std::string> lines,std::filesystem::path path={});
            //返回正文行数，空文件的占位行也计入
            size_t GetLineCount() const;
            //按零基行号取正文，越界时返回长期有效的空串
            const std::string& GetLineAt(size_t row) const;
            //只显示文件名，尚未命名时显示占位提示
            std::string GetDisplayName() const;
            //【ADV】按历史节点判断是否修改，内容相同的两次修改也能区分
            bool IsModified() const;
            //【ADV】删除一整行，最后一行被删后留下占位行
            void EraseLine(size_t row);
            //【ADV】在字节下标处插入一个字符
            void InsertCharacter(size_t row,size_t column,char value);
            //【ADV】删除给定字节位置的字符，行末插入点没有字符可删
            void EraseCharacter(size_t row,size_t column);
            //【ADV】删除同一行内至多指定个数的字符
            void EraseChars(size_t row,size_t column,size_t count);
            //【ADV】用新串替换行内片段，允许在末尾追加
            void ReplaceChars(size_t row,size_t column,size_t count,const std::string& text);
            //【ADV】将显示列换成字节下标，把插入点及其右侧移到下一行
            void SplitLine(size_t row,size_t column);
            //【ADV】直接拼接下一行，退格合并时保留原有空白
            void JoinLine(size_t row);
            //【ADV】保存到当前路径，未命名时由写入函数报告失败
            void Save();
            //【ADV】首次保存确定文件名，另存副本时保留原文件的保存节点
            void SaveAs(const std::filesystem::path& path);
        private:
            //【ADV】编辑器统一维护跨行修改、标记及撤销记录
            friend class Editor;
            //【ADV】写入指定路径，失败时抛出异常
            void WriteTo(const std::filesystem::path& path) const;
            //【ADV】分配新的修改编号，并记录是否保存最后的换行
            void Touch(bool newline=true);
            //正文每一行的内容
            std::vector<std::string> lines_;
            //当前文件路径
            std::filesystem::path path_;
            //【ADV】最后一行是否以换行符结束
            bool newline_=false;
            //【ADV】当前版本的编号
            size_t version_=0;
            //【ADV】上次成功保存时版本的编号
            size_t saved_=0;
            //【ADV】计数器，用于分配节点编号，每分配一个就+1，撤销改动不-1，以保证每个编号的唯一性
            size_t serial_=0;
    };
}

#endif
