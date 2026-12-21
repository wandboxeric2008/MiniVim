from pathlib import Path
import subprocess
import tempfile

# 【ADV】按评测反馈中的场景自编，方括号标出应当交换前景色和背景色的屏幕格
root=Path(__file__).resolve().parents[1]
# 【ADV】课程终端的默认前景色和背景色
normal='%ff0f0f0%b000000'
# 【ADV】交换后的真实颜色，不能用调色板编号代替
selected='%f000000%bf0f0f0'

# 【ADV】生成带颜色的正文采样、底栏和光标坐标，颜色标记不计入屏幕宽度
def snapshot(lines,row,col,mode):
    result=normal
    for line in lines:
        width=len(line.replace('[','').replace(']',''))
        result+=line.replace('[',selected).replace(']',normal)+' '*(80-width)+'\n'
    return result+(mode or '-- NORMAL --').ljust(80)+'\n'+str(row)+';'+str(col)+'\n'

# 【ADV】每组连续采样，确保收缩选区、退出和操作后没有残留的颜色
def check(point,initial,steps):
    script='<X100>'
    if initial:
        script+='i'+initial.replace(' ','<SP>').replace('\n','<CR>').replace('\t','<TAB>')+'<EX>gg0'
    expected=''
    for keys,lines,row,col,mode in steps:
        script+=keys+'<X><P-C0;0;'+str(len(lines))+';80><P-23;0;24;80><CURP>'
        expected+=snapshot(lines,row,col,mode)
    with tempfile.TemporaryDirectory() as folder:
        actual=subprocess.check_output([root/'vtemu/bin/vtemu','-l','24','-c','80','-x','50',root/'code'],
            cwd=folder,input=(script+'<E>').encode(),timeout=10).decode()
    if actual!=expected:
        index=next((i for i,(a,b) in enumerate(zip(actual,expected)) if a!=b),min(len(actual),len(expected)))
        raise AssertionError((point,index+1,actual[index:index+55],expected[index:index+55]))

# 【ADV】未指定模式时检查普通模式提示
v='-- VISUAL --'
ins='-- INSERT --'
cases=[
# 【ADV】同时采样查找输入、取消、复用和失败后的底栏及光标，避免只验证最终正文
('查找取消','abc',[('/foo',['abc'],0,0,'/foo'),('<EX>',['abc'],0,0,'')]),
('反向查找','aba',[('?a<CR>',['aba'],0,2,''),('/b<EX>n',['aba'],0,0,''),('N',['aba'],0,2,'')]),
('空串复用','aba',[('/a<CR>',['aba'],0,2,''),('?<CR>',['aba'],0,0,''),('/z<CR>nN',['aba'],0,0,'')]),
('选区中取消查找','abc',[('vl?a',['[ab]c'],0,1,'?a'),('<EX>',['[ab]c'],0,1,v),('<EX>',['abc'],0,1,'')]),
# 【ADV】从两侧选择同一个制表符，缩回选区后原来的空白格都应恢复颜色
('反选制表符','a\tbc',[('llvh',['a[   b]c'],0,3,v),('l',['a   [b]c'],0,4,v),('hd',['ac'],0,1,'')]),
('带次数选择','a\tbc',[('2v',['[a   ]bc'],0,3,v),('l',['[a   b]c'],0,4,v),('h',['[a   ]bc'],0,3,v)]),
('替换已存在的制表符','a\tbc',[('llh',['a   bc'],0,3,''),('4r<TAB>',['a   bc'],0,3,''),
    ('2r<TAB>',['a       c'],0,7,''),('hrQ',['aQ  c'],0,1,'')]),
('行末切换模式','ab\ncd',[('v$',['[ab ]','cd'],0,2,v),('V',['[ab]','cd'],0,1,'-- VISUAL LINE --'),
    ('v',['[ab]','cd'],0,1,v),('d',['','cd'],0,0,'')]),
(391,'abcd',[('l',['abcd'],0,1,''),('v',['a[b]cd'],0,1,v),('v',['abcd'],0,1,''),('vl<EX>',['abcd'],0,2,'')]),
(631,'abcd',[('v2l',['[abc]d'],0,2,v),('h',['[ab]cd'],0,1,v)]),
(712,'a b\n c',[('lvj',['a[ b ]','[ c]'],1,1,v)]),
(394,'ab\ncd',[('v$',['[ab ]','cd'],0,2,v)]),
(395,'ab\ncd',[('v99l',['[ab ]','cd'],0,2,v),('l',['[ab ]','cd'],0,2,v),('h',['[ab]','cd'],0,1,v)]),
(396,'a\nlong\nz',[('v$j',['[a ]','[long ]','z'],1,4,v),('j',['[a ]','[long ]','[z ]'],2,1,v)]),
(401,'ab\n\ncd',[('jv',['ab','[ ]','cd'],1,0,v),('d',['ab','cd'],1,0,'')]),
(613,'abcd',[('2lvhh',['[abc]d'],0,0,v),('2l',['ab[c]d'],0,2,v)]),
(614,'abcd\nx\n12345',[('3lvj',['abc[d ]','[x ]','12345'],1,1,v),('j',['abc[d ]','[x ]','[1234]5'],2,3,v)]),
(632,'abcd',[('lvld',['ad'],0,1,'')]),
(398,'abc\ndef\nghi',[('lv2jd',['ai'],0,1,'')]),
(399,'abcd',[('lvly',['abcd'],0,1,''),('p',['abbccd'],0,3,'')]),
(400,'abcd',[('lvlc',['ad'],0,1,ins),('Q<EX>',['aQd'],0,1,'')]),
(402,'abc',[('ddv',['[ ]'],0,0,v),('dP',['abc',''],0,0,'')]),
(403,'',[('vc',[''],0,0,ins),('x<EX>',['x'],0,0,'')]),
(615,'abcd',[('2lvhd',['ad'],0,1,'')]),
(616,'abcd',[('2lvhc',['ad'],0,1,ins)]),
(617,'abc',[('vly',['abc'],0,0,'')]),
(413,'abc\n',[('yljvyP',['abc',''],1,0,'')]),
(414,'abc\n\ndef',[('jvyggp',['a','bc','','def'],1,0,'')]),
(618,'abc',[('lvd',['ac'],0,1,'')]),
(620,'abc!',[('v2lc',['!'],0,0,ins)]),
(420,'ab\ncd',[('lv$d',['acd'],0,1,'')]),
(603,' a\n  b',[('vj>',['     a','      b'],0,5,'')]),
(604,'  a\n\n     b',[('v2j<L>',['a','',' b'],0,0,'')]),
(404,'a1!\nbC',[('vjl~',['A1!','Bc'],0,0,'')]),
(610,'aBcD',[('lvl~',['abCD'],0,1,'')]),
(611,'aBcD',[('2lvh~',['abCD'],0,1,'')]),
(612,'aB\ncD',[('lvj~',['ab','Cd'],0,1,'')]),
(619,'aB',[('v~',['AB'],0,0,''),('v~',['aB'],0,0,'')]),
(393,'a\tb\nxyz',[('vl',['[a   ]b','xyz'],0,3,v),('l',['[a   b]','xyz'],0,4,v)]),
(212,'abcde\n123456789',[('r<TAB>',['    bcde','123456789'],0,3,''),('j',['    bcde','123456789'],1,3,''),
    ('k02r<TAB>',['        cde','123456789'],0,7,''),('rX',['    Xcde','123456789'],0,4,'')]),
]
for point,initial,steps in cases:
    check(point,initial,steps)
print('Visual / Tab',len(cases),'/',len(cases))
