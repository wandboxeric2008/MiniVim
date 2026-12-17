#ifndef MINIVIM_KEY_HPP
#define MINIVIM_KEY_HPP

#include<cstddef>

namespace sjtu{
    //取低五位得到按住控制键时对应的字符编码
    constexpr char ControlKey(char key) noexcept{
        return key&0x1FU;
    }
    //区分普通字节和终端转义序列表示的特殊按键
    enum class KeyCode{
        Character,
        Escape,
        Enter,
        Backspace,
        Delete,
        Home,
        End,
        PageUp,
        PageDown,
        ArrowLeft,
        ArrowRight,
        ArrowUp,
        ArrowDown
    };
    //把按键种类和输入字节一起交给命令解析器
    struct KeyEvent{
        //特殊按键直接用种类识别
        KeyCode code_=KeyCode::Character;
        //普通按键的原始字节，特殊按键默认置零
        char value_=0;
        //用输入字节构造普通按键
        static constexpr KeyEvent Character(char value) noexcept{
            return {KeyCode::Character,value};
        }
        //同时判断按键种类和字符值
        constexpr bool IsCharacter(char expected) const noexcept{
            return value_==expected&&code_==KeyCode::Character;
        }
        //判断输入是否对应控制键与指定字母的组合
        constexpr bool IsControl(char expected) const noexcept{
            return IsCharacter(ControlKey(expected));
        }
    };
}

#endif
