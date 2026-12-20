#ifndef MINIVIM_EDITOR_HPP
#define MINIVIM_EDITOR_HPP

#include"Buffer.hpp"
#include"Command.hpp"
#include"Renderer.hpp"
#include"Terminal.hpp"
#include"Window.hpp"
#include"History.hpp"
#include"Register.hpp"
#include"Motion.hpp"

namespace sjtu{
    //【ADV】普通输入和替换允许的可打印字符，制表符另行处理
    inline bool Printable(char value){
        return value>=' '&&value<='~';
    }
    //【ADV】协调终端、窗口和正文，将一条完整命令归入同一次修改
    class Editor{
        public:
            //按启动路径打开文件，无参数时使用未命名的空缓冲区
            explicit Editor(const std::filesystem::path& path={});
            //循环绘制画面并处理输入直到退出
            void Run();
            //返回是否还要继续读取按键
            bool IsRunning() const noexcept;
        private:
            //【ADV】取得指定行的只读引用，在插入和删除行之后需要重新获取
            const std::string& Line(size_t row) const;
            //【ADV】把窗口中的显示列转换成编辑命令统一使用的字节列
            Position Cursor() const;
            //【ADV】根据当前模式钳制字节位置，同时更新期望显示列
            void Place(Position pos);
            //【ADV】将光标移到给定行的第一个非空格，纯空格行停在行尾
            void First(size_t row);
            //【ADV】字符和整行可视模式都需要保留固定端点
            bool Visual() const;
            //【ADV】按文本先后排列两个端点，字符选区包含光标所在字符
            Range Selected(bool display=false) const;
            //【ADV】退出选区时仅将虚拟行末钳制回末字符，普通位置不左移
            void LeaveVisual();
            //【ADV】保存选择长度，多行字符选区只需记住末行列数
            Selection Shape(Range range) const;
            //【ADV】从当前光标向后重建上次选区，单行按字符数扩展，多行按行数扩展
            void Select(Selection shape,size_t count);
            //【ADV】扣除行号宽度后更新视口，把模式、选区和命令提示一起交给绘制器
            void RefreshScreen();
            //【ADV】根据终端尺寸调整正文范围，返回包含分隔空格的行号宽度
            size_t Layout(ScreenSize size);
            //【ADV】先处理录制边界，再按模式分派，回放产生的按键不重复录制
            void ProcessKey(KeyEvent key);
            //【ADV】处理多键前缀和范围命令，再把独立命令交给相应模块
            void Execute(const EditorAction& action);
            //【ADV】执行无需额外移动的普通命令，快捷删除和修改仍沿用统一的范围处理
            void Normal(EditorAction action);
            //【ADV】进入插入模式时允许停在最后一个字符之后
            void EnterInsert(Position pos);
            //【ADV】决定进入位置，开行命令只在第一次进入时创建新行
            void StartInsert(char key);
            //【ADV】返回本次按键是否产生有效操作，供带次数的插入回放
            bool InsertKey(KeyEvent key);
            //【ADV】先重放有效按键再左移一次，修改命令的次数只作用于原范围
            void LeaveInsert();
            //【ADV】退出键结束整个编辑单元，其余按键仅记录有效操作
            void HandleInsert(KeyEvent key);
            //【ADV】抽取范围内的原文，整行寄存器额外保留最后的换行
            void Yank(Range range,bool allow_empty=false);
            //【ADV】删除选中的行或字符，跨行字符删除拼接剩余两端
            void Remove(Range range,bool change);
            //【ADV】按显示宽度重建前导空白，真正的空行不添加缩进
            void Shift(Range range,bool right);
            //【ADV】翻转范围内的英文字母，数字和标点只占用次数
            void ToggleCase(Range range);
            //【ADV】统一处理操作符、快捷删除和可视选区，空修改仍允许进入插入模式
            void Operate(Range range,char op);
            //【ADV】从当前位置连接若干行，每次只在需要时加一个分隔空格
            void JoinLines(size_t count);
            //【ADV】替换需要足够多的字符，失败时不动光标和历史
            void ReplaceChar(size_t count,char value);
            //【ADV】计算单词移动的落点，空行独立成词，向前找词尾时跳过空行
            Position Word(EditorAction action) const;
            //【ADV】记录所有允许重叠的匹配，取余后直接定位，避免大次数反复扫描
            std::optional<Position> Search(bool reverse,size_t count) const;
            //【ADV】从本行首个候选括号出发，只统计同种括号的深度
            std::optional<Position> Bracket() const;
            //【ADV】先在窗口副本上试算，操作符只取得范围，失败不改变原光标
            void Move(EditorAction action);
            //【ADV】按空白行划分段落，内含对象把连续空白行也作为一个独立区段
            Range Paragraph(bool around,size_t count) const;
            //【ADV】将跨行文本对象暂时展开为带换行的字符串，得到范围后再换回行列
            std::optional<Range> Object(EditorAction action) const;
            //【ADV】修改前暂存整份正文，提交时再去掉两端未变的行
            void Begin(Position cursor);
            //【ADV】没有有效操作时保留重做分支，净变化为零的有效操作只建立撤销记录
            void Commit();
            //【ADV】在宏结束、保存或撤销前把同组修改压缩成一条历史记录
            void FinishGroup();
            //【ADV】恰好替换历史记录中的行段，批量撤销结束后才修正光标
            void Undo(size_t count,bool redo);
            //【ADV】交换快照和目标行，即使光标已经移动到别处也恢复原来的行
            void RestoreLine();
            //【ADV】删除的行上的标记失效，后面的标记随整行插入和删除平移
            void MoveMarks(size_t row,size_t erased,size_t added);
            //【ADV】先按次数拼接寄存器，再一次性插入，避免多次改变光标
            void Put(EditorAction action);
            //【ADV】停止录制时同时生成可粘贴的文本，特殊键另由按键数组精确保存
            void StopRecording();
            //【ADV】播放前复制寄存器，防止宏运行期间覆盖自身，递归引用时停止展开
            void Play(char reg,size_t count);
            //【ADV】点命令复用完整操作，显式次数覆盖原次数，选区从当前光标重建
            void RepeatLast(EditorAction action);
            //【ADV】命令和查找共用输入框，取消查找时保留上一次搜索方向
            void HandleCommandLine(KeyEvent key);
            //【ADV】解析命令缩写、强制标志和参数，只有成功写入后才允许保存退出
            void ExecuteCommandLine();
            //实际编辑的文件
            Buffer buffer_;
            //终端设置及按键输入输出
            Terminal terminal_;
            //光标、期望列和滚动位置
            Window window_;
            //【ADV】回放宏期间不反复访问终端，沿用最近一次刷新时的行列数
            ScreenSize screen_;
            //负责将窗口内容转换为终端输出
            Renderer renderer_;
            //【ADV】保存尚未完成的普通命令
            NormalModeParser normal_parser_;
            //当前输入模式
            Mode mode_=Mode::Normal;
            //【ADV】搜索结束后要返回的模式
            Mode previous_=Mode::Normal;
            //底部输入框内的内容
            std::string command_;
            //文件错误提示
            std::string message_;
            //退出时结束主循环
            bool running_=true;
            //【ADV】区分冒号命令和两种查找方向
            char prompt_=':';
            //【ADV】绝对行号开关
            bool number_=false;
            //【ADV】相对行号开关
            bool relative_=false;
            //【ADV】上次提交的非空搜索串
            std::string pattern_;
            //【ADV】上一次搜索是否从后向前
            bool backward_=false;
            //【ADV】小写字母标记表
            Marks marks_;
            //【ADV】可视模式下固定的起始端
            Position anchor_;
            //【ADV】文本对象的右端可能恰在下一行行首，单靠光标无法区分换行与首字符
            std::optional<Range> visual_object_;
            //【ADV】最近一次完成的可视操作形状
            Selection selection_;
            //【ADV】当前正在执行的命令及插入内容
            Repeat current_;
            //【ADV】最近一次有净变化的完整修改
            Repeat repeat_;
            //【ADV】尚未提交到撤销历史的修改
            Change pending_;
            //【ADV】按编辑顺序排列的撤销记录
            std::vector<Change> history_;
            //【ADV】已生效的记录数，其余记录可重做
            size_t applied_=0;
            //【ADV】宏中的多次修改共用第一条有效命令开始时的正文与恢复位置
            std::optional<Change> group_;
            //【ADV】供大写U切换的单行快照
            std::optional<SavedLine> saved_line_;
            //【ADV】不指定寄存器时使用的内容
            Register unnamed_;
            //【ADV】小写字母对应的文本或宏
            std::array<Register,26> registers_;
            //【ADV】当前录制目标，零表示没有录制
            char recording_=0;
            //【ADV】最近一次停止录制的寄存器名
            char last_macro_=0;
            //【ADV】录制中的原始按键序列
            std::vector<KeyEvent> recorded_;
            //【ADV】标记调用中的宏，避免循环引用
            std::array<bool,26> playing_{};
            //【ADV】嵌套回放的层数
            size_t depth_=0;
    };
}

#endif
