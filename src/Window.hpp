#ifndef MINIVIM_WINDOW_HPP
#define MINIVIM_WINDOW_HPP

#include"Buffer.hpp"
#include"Types.hpp"

namespace sjtu{
    //【ADV】维护光标、纵向移动的期望列以及屏幕能容纳的正文范围
    class Window{
        public:
            //【ADV】正文至少留一行一列，底部另留一行显示提示
            void Resize(ScreenSize terminal_size);
            //【ADV】仅在光标越过视口时滚动刚好足够的距离
            void EnsureCursorVisible(const Buffer& buffer);
            //返回零基行号和屏幕显示列
            const Position& GetCursor() const;
            //返回当前可见区域，列偏移不含行号栏
            const Viewport& GetViewport() const;
            //【ADV】从屏幕列反查正文中的字节下标
            size_t CursorIndex(const Buffer& buffer) const;
            //【ADV】将过长的目标列限制到合法字符上，插入时允许多停一格
            void SetCursor(const Buffer& buffer,Position position,bool allow_line_end);
            //【ADV】字节下标不能直接当显示列，先算出制表符占据的宽度
            void SetCursorToIndex(const Buffer& buffer,size_t row,size_t index,bool insert=false);
            //【ADV】上下移动时保留期望列，短行只影响本次实际落点
            void Vertical(const Buffer& buffer,size_t row,bool visual=false);
            //【ADV】制表符仍算一个字符，替换后光标显示在它占用的最后一格
            void AlignTab(const Buffer& buffer);
            //按原有单步移动接口执行一次移动
            void ApplyMotion(const Buffer& buffer,Motion motion);
            //【ADV】按次数移动，行末使用最大值表示以后上下移动也要尽量到行末
            void ApplyMotion(const Buffer& buffer,Motion motion,size_t count,bool visual=false);
            //【ADV】调整视口顶部，单行滚动只在光标被挤出时移动，半屏滚动同时移动光标
            void Scroll(const Buffer& buffer,char key,size_t count,bool counted);
        private:
            //正文行号及实际显示列
            Position cursor_;
            //可见范围及滚动偏移
            Viewport viewport_;
            //【ADV】纵向移动的期望显示列，不随短行缩小
            size_t desired_column_=0;
    };
}

#endif
