#ifndef MINIVIM_RENDERER_HPP
#define MINIVIM_RENDERER_HPP

#include"Buffer.hpp"
#include"Window.hpp"
#include"Motion.hpp"
#include<optional>

namespace sjtu{
    //【ADV】绘制一帧所需的模式、底栏、行号选项与选区
    struct RenderState{
        //当前模式
        Mode mode_=Mode::Normal;
        //尚未提交的命令或查找内容
        std::string command_;
        //最近一次错误信息
        std::string message_;
        //【ADV】命令或搜索输入框的首字符
        char prompt_=':';
        //【ADV】是否显示绝对行号
        bool number_=false;
        //【ADV】是否显示相对行号
        bool relative_=false;
        //【ADV】包含分隔空格的行号栏宽度
        size_t width_=0;
        //【ADV】仅在可视模式下高亮该范围
        std::optional<Range> range_;
    };
    //【ADV】把可见正文与底栏组合成终端能够直接显示的一帧
    class Renderer{
        public:
            //【ADV】先裁剪显示列再添加颜色控制序列，避免控制字符占用正文宽度
            std::string Render(const Buffer& buffer,const Window& window,const RenderState& state) const;
    };
}

#endif
