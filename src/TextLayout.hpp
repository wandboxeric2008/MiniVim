#ifndef MINIVIM_TEXTLAYOUT_HPP
#define MINIVIM_TEXTLAYOUT_HPP

#include<string_view>

namespace sjtu{
    //制表位的间隔，每个制表符占到下一个制表位为止
    constexpr size_t tabStop=4;
    //给定当前显示列，计算输出一个字符后到达的显示列
    inline size_t NextScreenColumn(size_t column,char value){
        if(value=='\t'){
            return column+tabStop-column%tabStop;
        }
        return column+1;
    }
    //把显示列换成字符下标，制表符覆盖的各列都指向同一个字符
    inline size_t RenderColumnToBufferColumn(std::string_view line,size_t render_column){
        //已经处理的字符占用的显示列数
        size_t current=0;
        //逐个检查下标对应的字符是否覆盖目标列
        for(size_t index=0;index<line.size();index++){
            //下一个字符的起始列
            size_t next=NextScreenColumn(current,line[index]);
            if(render_column<next){
                return index;
            }
            current=next;
        }
        return line.size();
    }
    //把字节下标换成显示列，传入行长度时返回整行宽度
    inline size_t BufferColumnToRenderColumn(std::string_view line,size_t buffer_column){
        //从行首到指定字符之前的总宽度
        size_t column=0;
        //累加目标字符左侧各个字符的显示宽度
        for(size_t index=0;index<buffer_column;index++){
            column=NextScreenColumn(column,line[index]);
        }
        return column;
    }
}

#endif
