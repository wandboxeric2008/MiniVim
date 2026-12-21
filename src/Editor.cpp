#include"Editor.hpp"
#include<algorithm>

namespace sjtu{
    //用启动参数指定的路径初始化正文，终端随编辑器一起构造
    Editor::Editor(const std::filesystem::path& path):buffer_(path){}
    //每轮先刷新画面，再读取一个按键，退出后清屏
    void Editor::Run(){
        while(running_){
            RefreshScreen();
            ProcessKey(terminal_.ReadKey());
        }
        terminal_.ClearScreen();
    }
    //判断是否继续等待用户输入
    bool Editor::IsRunning() const noexcept{
        return running_;
    }
    //【ADV】取得指定行的只读引用，在插入和删除行之后需要重新获取
    const std::string& Editor::Line(size_t row) const{
        return buffer_.GetLineAt(row);
    }
    //【ADV】把窗口中的显示列转换成编辑命令统一使用的字节列
    Position Editor::Cursor() const{
        return {window_.GetCursor().row_,window_.CursorIndex(buffer_)};
    }
    //【ADV】根据当前模式钳制字节位置，同时更新期望显示列
    void Editor::Place(Position pos){
        window_.SetCursorToIndex(buffer_,pos.row_,pos.column_,mode_==Mode::Insert);
    }
    //【ADV】将光标移到给定行的第一个非空格，纯空格行停在行尾
    void Editor::First(size_t row){
        window_.ApplyMotion(buffer_,Motion::FileStart,row+1);
    }
    //【ADV】字符和整行可视模式都需要保留固定端点
    bool Editor::Visual() const{
        return mode_==Mode::Visual||mode_==Mode::VisualLine;
    }
    //【ADV】退出可视模式时保留活动端点，只有光标在换行格时才需退回正文
    void Editor::LeaveVisual(){
        //【ADV】切回普通模式前的字节下标
        Position pos=Cursor();
        mode_=Mode::Normal;
        visual_object_.reset();
        if(pos.column_&&pos.column_==Line(pos.row_).size()){
            Place(pos);
            //【ADV】换行格前若是制表符，退出后应停在它的末格
            window_.AlignTab(buffer_);
        }
    }
    //【ADV】显示时选中行末空白格，编辑时只把真实存在的行间换行计入范围
    Range Editor::Selected(bool display) const{
        if(visual_object_){
            return *visual_object_;
        }
        //【ADV】当前活动端点
        Position pos=Cursor();
        //【ADV】不依赖选择方向
        Range range{std::min(anchor_,pos),std::max(anchor_,pos),(mode_==Mode::CommandLine?previous_:mode_)==Mode::VisualLine};
        if(range.line){
            range.first.column_=0;
            range.last.column_=0;
        }
        else if(display||range.last.column_<Line(range.last.row_).size()){
            range.last.column_++;
        }
        else if(range.last.row_+1<buffer_.GetLineCount()){
            //【ADV】选中换行符等价于把右开端点放到下一行首，不包含下一行首字符
            range.last={range.last.row_+1,0};
        }
        return range;
    }
    //【ADV】保存选择长度，多行字符选区只需记住末行列数
    Selection Editor::Shape(Range range) const{
        //【ADV】选区跨越的行数
        size_t rows=range.last.row_-range.first.row_+1;
        //【ADV】多行时末行从零列起算
        size_t width=range.last.column_;
        if(rows==1&&!range.line){
            width-=range.first.column_;
        }
        return {rows,rows==1?std::max<size_t>(1,width):width,range.line};
    }
    //【ADV】从当前光标向后重建上次选区，单行按字符数扩展，多行按行数扩展
    void Editor::Select(Selection shape,size_t count){
        visual_object_.reset();
        anchor_=Cursor();
        mode_=shape.line?Mode::VisualLine:Mode::Visual;
        if(shape.line){
            window_.Vertical(buffer_,anchor_.row_+shape.rows*count-1);
        }
        else if(shape.rows==1){
            //【ADV】带次数的字符选择最多延伸到本行的换行格
            window_.SetCursorToIndex(buffer_,anchor_.row_,anchor_.column_+shape.columns*count-1,true);
        }
        else{
            //【ADV】右开端点为第零列时，实际选中的最后一格在上一行末尾
            size_t row=anchor_.row_+shape.rows*count-1;
            if(!shape.columns){
                window_.SetCursorToIndex(buffer_,row-1,std::string::npos,true);
            }
            else{
                //【ADV】复用跨行选区时，短行也允许选到换行格
                window_.SetCursorToIndex(buffer_,row,shape.columns-1,true);
            }
        }
        //【ADV】带次数选择和逐字符移动到同一制表符时使用相同的显示列
        if(!shape.line){
            window_.AlignTab(buffer_);
        }
    }
    //【ADV】扣除行号宽度后更新视口，让宏内后续的滚动也能使用正确的起点
    size_t Editor::Layout(ScreenSize size){
        //【ADV】行号与分隔空格共用的列数
        size_t width=0;
        if(number_||relative_){
            //【ADV】可能显示的最大行号
            size_t maximum=std::max(number_?buffer_.GetLineCount():0,relative_&&size.rows_?size.rows_-1:0);
            width=std::max<size_t>(4,std::to_string(maximum).size()+1);
            width=std::min(width,size.columns_?size.columns_-1:0);
            size.columns_-=width;
        }
        window_.Resize(size);
        window_.EnsureCursorVisible(buffer_);
        return width;
    }
    //【ADV】把模式、选区和命令提示一起交给绘制器
    void Editor::RefreshScreen(){
        screen_=terminal_.GetScreenSize();
        //【ADV】调整视口并保留本次绘制需要的行号宽度
        size_t width=Layout(screen_);
        //【ADV】可视模式输入查找串时也保留正在显示的选区
        RenderState state{mode_,command_,message_,prompt_,number_,relative_,width,{}};
        if(Visual()||(mode_==Mode::CommandLine&&(previous_==Mode::Visual||previous_==Mode::VisualLine))){
            state.range_=Selected(true);
        }
        terminal_.WriteOutput(renderer_.Render(buffer_,window_,state));
    }
    //【ADV】先处理录制边界，再按模式分派，回放产生的按键不重复录制
    void Editor::ProcessKey(KeyEvent key){
        if(key.IsControl('q')){
            running_=false;
            return;
        }
        if(recording_&&!depth_){
            if(mode_==Mode::Normal&&normal_parser_.Idle()&&key.IsCharacter('q')){
                StopRecording();
                return;
            }
            recorded_.push_back(key);
        }
        if(mode_==Mode::Insert){
            HandleInsert(key);
        }
        else if(mode_==Mode::CommandLine){
            HandleCommandLine(key);
        }
        else{
            message_.clear();
            if(key.code_==KeyCode::Escape){
                normal_parser_={};
                if(Visual()){
                    LeaveVisual();
                }
                return;
            }
            //【ADV】不完整的前缀不会触发编辑
            EditorAction action=normal_parser_.Feed(key,Visual());
            if(action.kind_!=ActionKind::None){
                Execute(action);
            }
        }
    }
    //【ADV】处理多键前缀和范围命令，再把独立命令交给相应模块
    void Editor::Execute(const EditorAction& action){
        current_={action,{},{},{}};
        //【ADV】主命令或操作符之后的移动
        char key=action.key_;
        //【ADV】有效次数
        size_t count=action.count_;
        //【ADV】命令执行前的光标
        Position pos=Cursor();
        if(In(action.prefix_,"ia")){
            //【ADV】找不到对象时保留原先选区
            auto range=Object(action);
            if(range&&Visual()){
                visual_object_=range;
                anchor_=range->first;
                mode_=range->line?Mode::VisualLine:Mode::Visual;
                //【ADV】半开范围转换成可视模式的实际端点
                Position end=range->last;
                if(!range->line&&range->first<end){
                    //【ADV】右开端点在下一行首时，选中的最后一格是上一行的换行符
                    if(!end.column_){
                        end.row_--;
                        end.column_=Line(end.row_).size();
                    }
                    else{
                        end.column_--;
                    }
                    window_.SetCursorToIndex(buffer_,end.row_,end.column_,true);
                    window_.AlignTab(buffer_);
                }
                else{
                    Place(end);
                }
            }
            else if(range&&action.op_){
                Operate(*range,action.op_);
            }
            return;
        }
        if(action.prefix_=='z'){
            if(In(key,"tzb")){
                window_.Scroll(buffer_,key,count,action.counted_);
                visual_object_.reset();
            }
            return;
        }
        if(In(key,"/?")||(key==':'&&!action.op_)){
            previous_=mode_;
            mode_=Mode::CommandLine;
            prompt_=key;
            command_.clear();
            return;
        }
        if(Visual()&&In(key,"dcy<>~")){
            Operate(Selected(),key);
        }
        else if((action.op_&&key==action.op_)||(!action.op_&&key=='Y')){
            //【ADV】重复操作符按完整行计算
            size_t last=std::min(buffer_.GetLineCount()-1,pos.row_+count-1);
            Operate({pos,{last,0},true},key=='Y'?'y':key);
        }
        else if(action.op_||action.motion_||In(key,"webWEB%nN`'")){
            Move(action);
        }
        else if(In(key,"vV")){
            //【ADV】重复相同模式则退出
            Mode next=key=='v'?Mode::Visual:Mode::VisualLine;
            visual_object_.reset();
            if(Visual()){
                if(mode_==next){
                    LeaveVisual();
                }
                else{
                    mode_=next;
                    //【ADV】行可视模式不保留字符选区的虚拟换行格
                    if(next==Mode::VisualLine&&pos.column_==Line(pos.row_).size()){
                        Place(pos);
                        window_.AlignTab(buffer_);
                    }
                }
            }
            else if(!action.counted_){
                anchor_=pos;
                mode_=next;
                //【ADV】从制表符上开始选取时，活动端显示在该字符的最后一格
                if(mode_==Mode::Visual){
                    window_.AlignTab(buffer_);
                }
            }
            else{
                //【ADV】无记录时各选择一个字符或一行
                Selection shape{1,1,key=='V'};
                Select(selection_.rows?selection_:shape,count);
            }
        }
        else if(key=='m'&&action.argument_>='a'&&action.argument_<='z'){
            marks_[action.argument_-'a']=pos;
        }
        else if(In(key,"\x05\x19\x04\x15")){
            window_.Scroll(buffer_,key,count,action.counted_);
            visual_object_.reset();
        }
        else if(!Visual()){
            Normal(action);
        }
    }
    //【ADV】执行无需额外移动的普通命令，快捷删除和修改仍沿用统一的范围处理
    void Editor::Normal(EditorAction action){
        //【ADV】普通模式的独立命令
        char key=action.key_;
        //【ADV】控制插入、替换或回放次数
        size_t count=action.count_;
        //【ADV】当前字节位置
        Position pos=Cursor();
        if(In(key,"iIaAoO")){
            StartInsert(key);
        }
        else if(In(key,"DC")){
            action.op_=key=='D'?'d':'c';
            action.key_='$';
            action.motion_=Motion::LineEnd;
            Move(action);
        }
        else if(In(key,"xX~")){
            //【ADV】字符操作不越过当前行
            Range range{pos,pos,false};
            if(key=='X'){
                range.first.column_-=std::min(pos.column_,count);
            }
            else{
                range.last.column_=std::min(Line(pos.row_).size(),pos.column_+count);
            }
            Operate(range,key=='~'?'~':'d');
        }
        else if(key=='J'){
            JoinLines(count);
        }
        else if(key=='r'){
            ReplaceChar(count,action.argument_);
        }
        else if(In(key,"pP")){
            Put(action);
        }
        else if(key=='q'&&!depth_&&action.argument_>='a'&&action.argument_<='z'){
            recording_=action.argument_;
            recorded_.clear();
        }
        else if(key=='@'||key=='Q'){
            Play(key=='Q'?last_macro_:action.argument_,count);
        }
        else if(key=='.'){
            RepeatLast(action);
        }
        else if(key=='u'||key==ControlKey('r')){
            FinishGroup();
            Undo(count,key!='u');
        }
        else if(key=='U'){
            RestoreLine();
        }
    }
}
