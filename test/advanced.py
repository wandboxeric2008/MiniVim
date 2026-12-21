import os,pty,termios,select,re
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
# 【ADV】每个按键等下一帧绘制完成才继续，单独的退出键不会和下一个按键混淆
def check(initial,keys,expected=None,cursor=None,screen=None,quit_result=None,resize=None):
    with tempfile.TemporaryDirectory() as folder:
        (Path(folder)/'other').write_text('def\n')
        (Path(folder)/'input').write_text(initial)
        master,slave=pty.openpty()
        termios.tcsetwinsize(slave,(10,40))
        proc=subprocess.Popen([root/'code','input'],cwd=folder,stdin=slave,stdout=slave)
        os.close(slave)
        def frame():
            out=b''
            while not out.endswith(b'\x1b[?25h'):
                assert select.select([master],[],[],2)[0],('等待画面超时',out)
                out+=os.read(master,65536)
            return out.decode()
        def send(seq,exit=False):
            for i,key in enumerate(seq):
                if resize and resize[0]==i:
                    termios.tcsetwinsize(master,resize[1:])
                os.write(master,b'\x1b[3~' if key=='␡' else key.encode())
                if not exit or i+1!=len(seq):
                    out=frame()
            return out
        try:
            out=frame()
            if quit_result is not None:
                send(keys,True)
                assert proc.wait(timeout=2)==0
                assert (Path(folder)/'input').read_text()==quit_result
                return
            if keys:
                out=send(keys)
            if cursor:
                got=tuple(int(n)-1 for n in re.findall(r'\x1b\[(\d+);(\d+)H',out)[-1])
                assert got==cursor,(got,cursor)
            if screen is not None:
                visible=re.sub(r'\x1b\[[?0-9;]*[A-Za-z]','',out).split('\r\n')
                assert visible[:len(screen)]==screen,(visible,screen)
            # 【ADV】按原始终端序列检查行号颜色及重置位置，不能只比较去色后的文字
            if keys==':set nu\rj':
                assert '\x1b[38;2;165;42;42m  1\x1b[0m a' in out,out
                assert '\x1b[38;2;255;255;0m  2\x1b[0m b' in out,out
            if keys in ('vl','v/ab',':set nu\rvl'):
                assert '\x1b[38;2;0;0;0;48;2;240;240;240m' in out and '\x1b[7m' not in out,out
            if expected is not None:
                send(':wq result\r',True)
                assert proc.wait(timeout=2)==0
                actual=(Path(folder)/'result').read_text()
                assert actual==expected,(actual,expected)
        finally:
            if proc.poll() is None:
                proc.kill()
            proc.wait()
            os.close(master)

cases=[
('abc\nx\n123456\n','$ljj',None,(2,5)),
('abc\n\n123456\n','2ljhj',None,(2,2)),
('  a\n    \nbc\n','2gg^',None,(1,3)),
('abc\ndef\n','2$2h2$',None,(1,0)),
('ab cd.ef\n\n  \ngh\n','4w',None,(1,0)),
('ab cd.ef\n\n  \ngh\n','5e',None,(3,1)),
('ab cd.ef\n\n  \ngh\n','Gge',None,(1,0)),
('ab cd.ef\n\n  \ngh\n','G2gE',None,(0,7)),
('ab cd.ef\n','WE2B',None,(0,0)),
('(")"x)\n','%',None,(0,5)),
('a\nb\n  cc\nd\n','51%',None,(2,2)),
('ab\ncd\n','jlmaOxx\x1bgg\x60a',None,(2,1)),
('ab\ncd\n','jlma0ix\x1bgg\x60a',None,(1,1)),
('aaaa\n','/aa\r999999999999nN',None,(0,1)),
('one two one\n','?one\r',None,(0,8)),
('abc\n','2iZ\x1b','ZZabc\n',(0,1)),
('  abc\n','3IQ\x1b','  QQQabc\n'),
('abc\n','2aZ\x1b','aZZbc\n'),
('abc\n','2AZ\x1b','abcZZ\n'),
('abc\n','2oZ\x1b','abc\nZZ\n'),
('abc\n','2OZ\x1b','ZZ\nabc\n'),
('a\nbc\n','A␡␡\x1b','ac\n'),
('a\nbc\n','jix\x08\x08\x1b','abc\n'),
('abcde\n','3l2Xx','ae\n'),
('a b c d e\n','2d2w','e\n'),
('one\ntwo\n','dw','\ntwo\n'),
('a\nb\nc\nd\n','j2dd','a\nd\n'),
('abc\ndef\nxyz\n','l2D','a\nxyz\n'),
('abc def\n','cwX\x1b','X def\n'),
('abc def\n','wCxy\x1b','abc xy\n'),
('a\nb\nc\n','2ccX\x1b','X\nc\n'),
('ab\n','chX\x1b','Xab\n'),
('ab\n','2r ','  \n'),
('ab\n','3rX','ab\n'),
('a\n\tb\n','2>>j<<','    a\n    b\n'),
('a\nb\nc\n','>j','    a\n    b\nc\n'),
('abc\n','yl2p','aaabc\n'),
('a\nb\nc\n','2YGP','a\nb\na\nb\nc\n'),
('abc\n','"axl"ap','bca\n'),
('abc\n','qaxqQ','c\n'),
('abc\n','qaA!\x1bq2@a','abc!!!\n'),
('abc\n','3~','ABC\n'),
('a\n b\n )\n','3J','a b)\n',(0,3)),
('abcd\n','x2.','d\n'),
('abc\n','iZ\x1b.','ZZabc\n'),
('abcd\n','xx2u\x12','bcd\n'),
('abc\nxyz\n','xxjU','abc\nxyz\n',(0,0)),
('abc\n','xUUu','abc\n'),
('abcdef\n','v2ld','def\n'),
('abcdef\n','v2lcX\x1b','Xdef\n'),
('abcdef\n','v2ly$p','abcdefabc\n'),
('a\nb\nc\n','Vj>','    a\n    b\nc\n'),
('abcd\n','3v~','ABCd\n'),
('abc\n','vl',None,(0,1),['abc']),
('abc def\n','diw',' def\n'),
('abc def\n','daw','def\n'),
('ab.cd ef\n','diW',' ef\n'),
('ab.cd ef\n','daW','ef\n'),
('Hi! Next.\n','dis',' Next.\n'),
('Hi! Next.\n','das','Next.\n'),
('a\nb\n \nc\n','dip',' \nc\n'),
('a\nb\n \nc\n','dap','c\n'),
('a(b(c)d)e\n','4ld2ib','a()e\n'),
('abc\n','d/ca\r','abc\n'),
('abcabc\n','d/c\r','cabc\n'),
('abc\n','iX\x1b:q\r:e other\r','Xabc\n'),
('abc\n','iX\x1b:e! other\r','def\n'),
('abc\n','iX\x1b:w\rA!\x1b:edit!\r','Xabc\n'),
('abc','', 'abc'),
('abc\n','dd',''),
('abc\n','D','\n'),
('a\nb\nc\n',':set nu\r:set rnu\rj',None,(1,4),['  1 a','2   b','  1 c']),
]
for pair in ['()','[]','{}','<>','""',"''",chr(96)*2]:
    for key in set(pair):
        for mode in 'ia':
            cases.append(('x'+pair[0]+'abc'+pair[1]+'y\n','2ld'+mode+key,'x'+(pair if mode=='i' else '')+'y\n'))
for key,row,top in [('zt',0,9),('zz',4,5),('zb',8,1),('\x05',7,2),('\x19',8,0),('\x04',8,5),('\x15',5,0)]:
    cases.append((''.join(str(i)+'\n' for i in range(20)),'10G'+key,None,(row,0),[str(top)]))
cases.extend([
('a\nb\nc\n','99G999999999999999k',None,(0,0)),
('abc\nx\nabcdef\n','$vjlj',None,(2,6)),
('a b c\n','2w2b',None,(0,0)),
('abc fi..\n','eWgE',None,(0,2)),
('a\tb\n','2h2l',None,(0,4)),
('abc\nx\n','dgg','x\n'),
('abc\nx\n','jykp','abc\nabc\nx\nx\n'),
('a\nb\nc\nd\n','2d25%','c\nd\n'),
('a\nb\nc\nd\n','101%',None,(0,0)),
('a(b(c)d)e\n','l%d%','ae\n'),
('abc\n','ldzrZ','aZc\n'),
('abc\ndef\n','j2c$x','abc\nef\n'),
('abc\ndef\n','2d2d',''),
('a\nb\nc\n','jma0ddgg\x60a',None,(0,0)),
('abc\n','2ia\x08b\x1b','bbabc\n'),
('a\nb\n','i␡␡\x1b','b\n'),
('abc\n','9999999999iZ\x1b0',None,(0,0),['Z'*40]),
('a\nb\n','yjP','a\nb\na\nb\n'),
('abc\n','"ayyx"ap','bc\nabc\n'),
('abc\n','"ayw0"ap','aabcbc\n'),
('abc\n','qaxlqu@a','bc\n'),
('abcdef\n','qaxxq@au','cdef\n'),
('abc\n','qaA!\x1bqQ.','abc!!!\n'),
('abc\n','A!\x1bux\x12','ab\n'),
# 【ADV】课程约定在非空白处执行cw与ce等价，即使光标已在单字符词的末尾
('a b c\n','cwZ\x1bw.','Z Z\n'),
('a b c\n','ceZ\x1bw.','Z Z\n'),
('abc foo bar\n','2lcEX\x1b','abX bar\n'),
('abcdef\n','vld.','ef\n'),
('abcdef\n','v2l~.','abcdef\n'),
('one two\n','viwd',' two\n'),
('a(b)c\n','ldib','a()c\n'),
('one two\n','ciwX\x1b','X two\n'),
('abc\n','rxu\x12','xbc\n',(0,0)),
('abc\n','A!\x1bu\x12','abc!\n',(0,3)),
('abc\n','iX\x08\x1b:e other\r','abc\n'),
('abc\n','iX\x08\x1bu:e other\r','def\n'),
('abc\n','ra:e other\r','abc\n'),
('abc\n','A!\x1b:w!\ru\x12:e other\r','def\n'),
('abc\n','A!\x1b:edit!\r','abc\n'),
('abc\n','A!\x1b:wq! missing/file\r','abc!\n'),
('a\nb\nc\n',':set rnu\rj',None,(1,4),['  1 a','  0 b','  1 c']),
('a\nb\nc\n',':set nu\r:set nonu\rj',None,(1,0),['a','b','c']),
('abc\n','/b\r/a\x1bn',None,(0,1)),
('abc\nabc\n','/b\rN',None,(1,1)),
('x\nabc\n','j2l?x\r',None,(0,0)),
('a'*43+'b\n','$',None,(0,39),['a'*39+'b']),
])
cases.extend([
('abc\n',':q\r',None,None,None,'abc\n'),
('abc\n','iX\x1b:q!\r',None,None,None,'abc\n'),
('abc\n','iX\x1b:w\r:q\r',None,None,None,'Xabc\n'),
('abc\n','iX\x1b:wq!\r',None,None,None,'Xabc\n'),
('abc\n','iX\x1b:write!\rA!\x1b:quit!\r',None,None,None,'Xabc\n'),
('abc\n','iX\x1b:edit! other\r:wq\r',None,None,None,'abc\n'),
('abc\n','2rxu:q\r',None,None,None,'abc\n'),
('abc\n','ix\x08\x1bu:q\r',None,None,None,'abc\n'),
])
# 【ADV】计数、期望列、空行、换行边界和多键前缀
cases.extend([
('abcdef\nx\nlonger\n','4lj0j',None,(2,0)),
('abcdef\nx\nlonger\n','4ljlj',None,(2,4)),
('abcdef\nx\nlonger\n','4ljaj\x1bj',None,(2,1)),
('a\n\nabc\n','2$k',None,(0,0)),
('abc\n\nabcdef\n','jhk$2j',None,(2,5)),
('abc\n  z\n','99999999999999999gg0^',None,(1,2)),
('abc\na b\n','gxdx', 'abc\na b\n'),
('abc\n','2d3\x1bx','bc\n'),
('abc\n','2d99999999999999l','\n'),
('a\nb\nc\n','999999999999d999999999999d',''),
('a\n\n \n\nb\n','w2w',None,(4,0)),
('a\n\n \n\nb\n','G2B',None,(1,0)),
('a\n\n \n\nb\n','gE',None,(0,0)),
('ab.-cd e\n','wge',None,(0,1)),
('ab.-cd e\n','WgE',None,(0,5)),
('a b c\n','cwX\x1b','X c\n'),
('abc foo bar\n','2lcWX\x1b','abX bar\n'),
('a b c d\n','2ceX\x1b','X d\n'),
('abc def\n','999dw','\n'),
('abc def\n','999yw$p','abc defabc def\n'),
('abc\nxyz\n','2dw',''),
('abc\nxyz\n','d2$',''),
('abc\nxyz\n','2D',''),
('abc\nxyz\n','djP','abc\nxyz\n\n'),
('ab\ncd\n','ll2chQ\x1b','Qb\ncd\n'),
('abc\n','yjP','abc\n'),
('abc\n','yl0dhp','aabc\n'),
('abc\n','ckx','bc\n'),
('abc\n','lyhP','aabc\n',(0,0)),
('abc\n','l2r\t','a\t\t\n',(0,7)),
('abc\n','lr\x1bx','ac\n'),
('a\n \tb\nc\n','3J','a b c\n',(0,3)),
('a\n b\n c\n','l3Ju\x12','a b c\n',(0,0)),
('a\n\n \n','3>>','    a\n\n     \n'),
(' a\n  b\nc\n','2>2>','     a\n      b\n    c\n'),
('a\nbc\n','>/bc\r','    a\nbc\n'),
('abc\n','>h','abc\n'),
])
# 【ADV】查找、括号、标记和跨行编辑共同作用
cases.extend([
('abc\n','l/ab',None,(0,1)),
('abc\n','/bc\x08\r',None,(0,1)),
('abc\n','/bc␡\r',None,(0,1)),
('a b bc\n','/bc\x08\r',None,(0,4)),
('a b bc\n','/bc␡\r',None,(0,4)),
('a a a\n','/a\r?\rN',None,(0,2)),
('a a a\n','/a\r/no\rn',None,(0,2)),
('a a a\n','/a\r?z\x1bn',None,(0,4)),
('abc\n','c/a\rX\x1b','Xabc\n'),
('a b c\n','$d/a\r','c\n'),
('abc\n','yl0d/a\rp','aabc\n'),
('abc\n','c/notfound\rx','bc\n'),
('a/b?c\\d\n','/?c\\\r',None,(0,3)),
('a\nb\nc\n','2d30%','c\n'),
('a\nb\nc\n','2d60%','a\nb\nc\n'),
('a([)]\n','%',None,(0,3)),
('(\\)x)\n','%',None,(0,4)),
('x {a\n{b}\n}\n','%',None,(2,0)),
('[(x)\n','%',None,(0,0)),
('a\nb\nc\n','jmaOq\x1bkdd\x60a',None,(1,0)),
('abc\nxyz\n','lma0i\r\x1bG\x60a',None,(1,1)),
('abc\nxyz\n','lma0iqq\x1bG\x60a',None,(0,1)),
('abc\nxyz\n','lma0ddG\x60a',None,(0,0)),
('abc\nxyz\n','lma0dduG\x60a',None,(0,1)),
])
# 【ADV】文本对象、可视选区、寄存器、点命令和历史位置
cases.extend([
('foo bar baz\n','d2iw','bar baz\n'),
('foo bar baz\n','d2aw','baz\n'),
('foo bar baz\n','d2aW','baz\n'),
('a b c\n','viwiwd',' b c\n'),
('aa bb cc\n','viwiwd','bb cc\n'),
('a (b(ce)d) e\n','4lvi)i)d','a () e\n'),
('abc(def)g\n','dib','abc()g\n'),
('a()b\n','ldi(','a()b\n'),
('ab\ncd\n','vjd','d\n'),
('abc\ndef\n','llVdu','abc\ndef\n',(0,0)),
('abc\ndef\n','llV~','ABC\ndef\n',(0,0)),
('abc\ndef\n','llVcc\x1b','c\ndef\n'),
('a (b\n)c\n','vi(d','a ()c\n'),
('ab\ncd\nef\n','Vj~','AB\nCD\nef\n'),
('abc\nxyz\n','vVvd','bc\nxyz\n'),
('a b c d e\n','2vyp','aa  b c d e\n'),
('aa bb cc dd\n','viwyw2vd','aa c dd\n'),
('a\nb\nc\nd\n','VdyG','b\nc\nd\n'),
('one! Two? Three.\n','d2is',' Three.\n'),
('one! Two? Three.\n','d2as','Three.\n'),
('a\n\nb\n\nc\n','d2ip','\nc\n'),
('a\n\nb\n\nc\n','d2ap','c\n'),
('a\nb\n','yyddP','a\nb\n'),
('a\nb\n','ddp','b\na\n'),
('a\nb\n','ddP','a\nb\n'),
('a\n','ddp','\na\n'),
('a\n','ddP','a\n\n'),
('abcdef\n','"a2x"ap','cabdef\n'),
('abc\n','"ayiww"aP','ababcc\n'),
('a b c\n','dwl.u\x12','bc\n'),
('abcdef\n','lxrh.','ahdef\n'),
('abcdef\n','lxra.u','aadef\n'),
('abc\n','xrb.','c\n'),
('abc\n','xA!\x08\x1b.','b\n'),
('abc\n','A!\x1buyl\x12','abc!\n'),
('abc\n','A!\x1bu/abc\r\x12','abc!\n'),
('abc\n','A!\x1buU\x12','abc\n'),
('abc\n','l2Xu\x12','bc\n',(0,0)),
(' abc\nxyz\n','2lddu',' abc\nxyz\n',(0,2)),
(' abc\nxyz\n','jldku',' abc\nxyz\n',(0,0)),
('abc\n','lA!\x1bu','abc\n',(0,2)),
('abc\n','lA!\x1bu\x12','abc!\n',(0,3)),
('abc\n','iX\x1b99999999999u99999999999\x12','Xabc\n'),
('abc\n','qaiZ\x08X\x1bq2@au','Xabc\n'),
('abc\n','qaA!\x1bq3Qu','abc!\n'),
('abc\n','qaA!\x1bq3Qu\x12','abc!!!!\n'),
('abc\n','qaxqqb@aqqc@bq','\n'),
('abc\n','qaA!\x1bq@a.u','abc!!\n'),
('abc\n','qaix\x1bq"ayl@a','abc\n'),
])
# 【ADV】文件状态和行号、滚动、水平裁剪
cases.extend([
('abc','ra','abc\n'),
('abc','rxu','abc'),
('abc\n','iX\x1b:w copy\r:e other\r','Xabc\n'),
('abc\n','iX\x1b:w copy\r:e!\r','abc\n'),
('abc\n','iX\x1b:wq bad/path\r:e!\r','abc\n'),
('abc\n','iX\x1b:e! other\ru','def\n'),
('abc\n','iX\x1b:e! other\r.','Xdef\n'),
('abc\n','l:write!\r:edit!\r',None,(0,0)),
('a\nb\n',':set nu\rj',None,(1,4),['  1 a','  2 b']),
('a\nb\n',':set nu\r:set rnu\rj:set nonu\r',None,(1,4),['  1 a','  0 b']),
('a\nb\n',':set rnu\r:set nornu\r',None,(0,0),['a','b']),
('x\n'*1000,':set nu\rG',None,(8,5),[' 992 x']),
('x\n'*1000,':set rnu\rG',None,(8,4),['  8 x']),
('x\n'*999,':set nu\rO\x1b',None,(0,5),['   1 ']),
('x\n'*999,':set nu\rO\x1bu',None,(0,4),['  1 x']),
('a'*45+'\n',':set nu\r$',None,(0,39),['  1 '+'a'*36]),
('abc\nx\nabcdef\n','$\x05j',None,(1,5)),
('abc\nx\nabcdef\n','$2\x04',None,(0,5)),
('abc\nx\nabcdef\n','$3\x04\x15',None,(0,2)),
])

# 【ADV】标记在修改之后设置，撤销和重做只应影响它所在的行
cases.extend([
('abc\ndef\n','xjlmaugg\x60a',None,(1,1)),
('abc\ndef\n','ddlmaugg\x60a',None,(1,1)),
('abc\ndef\n','ddujlma\x12$\x60a',None,(0,1)),
('abc\ndef\n','O\x1bGmaul\x60a',None,(1,0)),
('abc\ndef\n','maGjma0xugg\x60a',None,(1,0)),
('abc\ndef\n','maGo\x1bgg\x60a',None,(0,0)),
('abc\ndef\n','jma0ggyyP\x60a',None,(2,0)),
('abc\ndef\n','jma0ggJ\x60a',None,(0,3)),
('aaa\nbbb\nccc\n','qaO#\x1bjq@aGmalu0\x60a',None,(3,0)),
('a\nb\nc\n','qaxjxqgg@aU','\nb\nc\n'),
('abcdef\n','qax:w\rxxq@au','ef\n'),
('abcdef\n','qax:w\rxxq@au:q\r',None,None,None,'ef\n'),
('abcdef\n','qax:w\rxxq@auu','def\n'),
('abcdef\n','qaxq@a@auu','bcdef\n'),
('abcdef\n','qaxqqb@a@bq@bu','cdef\n'),
('abcdef\n','qaix\x1bq1000@au','xabcdef\n'),
('abc\n','qaA!\x1bq3@au\x12.','abc!!!!!\n'),
('abc\n','qaix␡\x1bqu@a','xbc\n'),
('abc\ndef\n','qaiZ\rQ\x08!\x1bquQ','Z\n!abc\ndef\n'),
('abcd\n','qaxq"ayl@a','bcd\n'),
('abc\n','qaxqqbx@aq@bu','c\n'),
('abc\n','qaA!\x1bqqb@a@aq@bu','abc!!!\n'),
('abc\n','qaA!\x1bqqb@a@aq@bU','abc\n'),
('a\nb\n','qaA!\x1bjA?\x1bquugg@aU','a!\nb\n',(1,0)),
('a\nb\n','qaA!\x1bjA?\x1bquugg@au','a\nb\n',(0,0)),
('a\nb\n','qaA!\x1bjA?\x1bquugg@au\x12','a!\nb?\n',(0,1)),
('a\nb\n','qaA!\x1bjA?\x1bquugg@a.','a!\nb??\n'),
('a\nb\n','qaA!\x1bjA?\x1bquugg@aUu','a!\nb?\n'),
('abc\nbcd\n','ma0xjU\x12','abc\nbcd\n'),
('abc\nbcd\n','lrxj2U','abc\nbcd\n',(0,1)),
('abc\nbcd\n','lrxj2UU','axc\nbcd\n',(0,1)),
('abc\nbcd\n','lrxj2UUu\x12','axc\nbcd\n'),
('abc\n','xuqalqu\x12','bc\n'),
('abc\n','xur\x1b\x12','bc\n'),
('abc\n','xu3rZ\x12','ZZZ\n'),
('abc\n','xui\x1b\x12','bc\n'),
('abc\n','xuiX\x08\x1b\x12','abc\n'),
('abc\n','xuiX\x08\x1bu\x12','abc\n'),
('abc\n','2xurZ\x12','Zbc\n'),
('abc\n','xU:q\rx','bc\n'),
('abc\n','A!\x1b:w\ru:q\rx','ab\n'),
('abc\n','x:w\ru\x12:q\r',None,None,None,'bc\n'),
])
# 【ADV】搜索、可视操作、文字对象和窗口滚动交错
cases.extend([
('aa bb cc\n','v/cc\rd','c\n'),
('aa bb cc\n','v/cc\x1bd','a bb cc\n'),
('abc\ndef\n','lV?abc\x1bd','def\n'),
('a x b x c\n','d/x\r.','x c\n'),
('abXcdXef\n','c/X\rQ\x1bl.','QQXef\n'),
('a b c d\n','wciwX\x1bw.','a X X d\n'),
('abc\ndef\nghi\n','Vd.','ghi\n'),
('abc\ndef\nghi\n','Vj>j.','    abc\n        def\n    ghi\n'),
('a\nb\nc\nd\n','Vjy2v~','A\nB\nC\nD\n'),
('abc\nxyz\n','vlcl\x1bj0.','lc\nlz\n'),
('abc\nxyz\n','lvj~','aBC\nXYz\n'),
('abc\nxyz\n','jlvkyP','a'+'bc\nxy'+'bc\nxyz\n'),
('a "hi" b\n','vi"i"d','a "" b\n'),
('a \x60hi\x60 b\n','vi\x60d','a \x60\x60 b\n'),
('a "h\\"i" b\n','di"','a "" b\n'),
('a (b\n)c\n','vi(yP','a (b\nb\n)c\n'),
('abc\n','vll\x1bdl','ab\n'),
('a\nb\nc\n','Vj<','a\nb\nc\n'),
('  a\n\tb\nc\n','Vj<','a\nb\nc\n'),
('a\nb\nc\n','Vj>u','a\nb\nc\n',(0,0)),
('  a\nx\n','2ljyk',None,(0,2)),
('x\n'*15,'qaGggq@a',None,(0,0)),
('x\n'*15,'qaGkqgg@a',None,(7,0)),
('x\n'*15,'Gztgg2\x05',None,(0,0)),
('x\n'*15,'Gzt999\x19',None,(8,0)),
('x\n'*15,'Gzb999\x05',None,(0,0)),
('x\n'*15,'Gzz',None,(4,0)),
('x\n'*15,'Gzt2\x15',None,(0,0)),
('x\n'*15,'Gzt2\x19',None,(2,0)),
])

# 【ADV】空文件、开行、跨行回放和大范围连接
cases.extend([
('\nb\n','dw','b\n'),
('\nb\n','dwu','\nb\n'),
('a\n','ddddP','a\n\n'),
('a\n','ddyyP','a\n\n'),
('\n','dd',''),
('','dd:q\r',None,None,None,''),
('','ccz\x1b','z\n'),
('','iZ\x1b','Z\n'),
('','o\x1b','\n\n'),
('a\nb\n','i\r\x08\x1b','a\nb\n'),
('abc\nxyz\n','lma0i\r\x08\x1bG\x60a',None,(0,1)),
('abc\nxyz\n','lmaO␡\x1bG\x60a',None,(0,1)),
('a\nb\n','2iZ\r\x1b','Z\nZ\na\nb\n'),
('a\nb\n','2iZ\r\x1bu','a\nb\n',(0,0)),
(' x\n y\nz\n','2ic␡\x1b','cc\n y\nz\n'),
('aaa\nbbb\n','2i␡\x1b','a\nbbb\n'),
('aaa\nbbb\n','9999999999i␡\x1b','\n'),
('text\n','i\x08\x1b:q\r',None,None,None,'text\n'),
('text\n','A␡\x1b:q\r',None,None,None,'text\n'),
('a()\n','lci(x','a)\n'),
('a (hi) (ab)\n','d2ib','a (hi) (ab)\n'),
('abc (a (b))\n','dib','abc ()\n'),
('ab(cd) (ef)\n','3ld2ib','ab(cd) (ef)\n'),
('a \\(x\\) (b)\n','dib','a \\(x\\) ()\n'),
('a\n b\n c\n d\n','Gmakmajgg999999J\x60a','a b c d\n',(0,5)),
('a\n b\n c\n d\n','Gmagg3J\x60a','a b c\n d\n',(1,1)),
('a\n b\n c\n d\n','Gmagg3Ju\x60a','a\n b\n c\n d\n',(3,1)),
('a\n'*12000,'999999999J','a '+'a '*11998+'a\n'),
('abc\n','2iA\x1b0.','AAAAabc\n'),
('abc\n','2iA\x1b03.','AAAAAabc\n'),
('abbc\n','iA\x1b0rA$.','AabbAc\n'),
('a1b2c3\n','2~.','A1B2c3\n'),
('a1b2c3\n','~l2~.','A1B2C3\n'),
('a\nb\nc\n','2>>j.','    a\n        b\n    c\n'),
('abcd\n','"ax"ap.','baacd\n'),
('abc\n','xP.','aabc\n'),
('abc\n','qaxqQ.','\n'),
('abc\n','qaxqu@au\x12','bc\n'),
('abc\n','qa@aq@a','abc\n'),
('abc\n','"ayl@a\x1b','abc\n'),
])

# 【ADV】缩小与放大终端后，下一次刷新只做保持光标可见所需的滚动
cases.extend([
('a'*50+'\n','$1',None,(0,9),['a'*10],None,(1,6,10)),
('a'*50+'\n',':set nu\r$1',None,(0,9),['  1 aaaaaa'],None,(9,6,10)),
('a'*50+'\n','$1',None,(0,39),['a'*40],None,(1,10,80)),
('x\n'*20,'G1',None,(3,0),['x']*4,None,(1,5,40)),
('x\n'*20,'Gzz',None,(3,0),None,None,(1,9,40)),
('x\n'*20,'Gzb',None,(7,0),None,None,(1,9,40)),
('x\n'*20,'Gzt',None,(0,0),None,None,(1,9,40)),
('abc\n',':set nu\r1',None,(0,1),[' a'],None,(8,3,2)),
('abc\n',':set rnu\r1',None,(0,5),['   0 abc'],None,(9,1001,40)),
('a\nb\n',':set nu\r:set rnu\rj',None,(1,4),['  1 a','2   b']),
('abc\n','v/ab',None,(0,0),['abc']),
('abc\n',':set nu\rvl',None,(0,5),['  1 abc']),
('abc\n','l?no',None,(0,1),['abc']),
('abc\n','l:wr',None,(9,3),['abc']),
])

# 【ADV】替换制表符后按显示列移动，编辑、撤销、重复仍按字节处理
cases.extend([
('abc\n123456\n','r\tj',None,(1,3)),
('abc\n123456\n','r\tjk',None,(0,3)),
('abc\n123456\n','r\tjkrX','Xbc\n123456\n',(0,0)),
('abc\n','2r\tu','abc\n',(0,0)),
('abc\n','2r\tu\x12rX','X\tc\n',(0,0)),
('a\tbc\n','lrZ','aZbc\n',(0,1)),
('a\tbc\n','2rZ','ZZbc\n',(0,1)),
# 【ADV】用四列制表位与 Vim 对照，替换失败前后都停在同一制表符的末格
('a\tbc\n','l',None,(0,3)),
('a\tbc\n','l4r\t','a\tbc\n',(0,3)),
('a\tbc\n','llh',None,(0,3)),
('a\tbc\n','llhrZ','aZbc\n',(0,1)),
('a\tbc\n','llh2r\t','a\t\tc\n',(0,7)),
('a\tbc\n','llh2r\thrQ','aQ\tc\n',(0,1)),
('a\tbc\n','lr\tj',None,(0,3)),
('a\tbc\n','l1000000r\tj',None,(0,3)),
('a\tbc\n','2v',None,(0,3)),
('a\tbc\n','llvh',None,(0,3)),
('a\tbc\n','llvhd','ac\n',(0,1)),
('a\tbc\n','llvhcQ\x1b','aQc\n',(0,1)),
('a\t\n','v$\x1b',None,(0,3)),
('a\t\n','v$V',None,(0,3)),
('a\t\n','v$Vvd','\n',(0,0)),
('ab\n\t\nabc\n','lvjj',None,(2,1)),
('ab\n\t\nabc\n','lvj',None,(1,3)),
('ab\ncd\n','v$V',None,(0,1)),
('ab\ncd\n','v$Vvd','\ncd\n',(0,0)),
('ab\ncd\n','v$Vv~','AB\ncd\n',(0,0)),
('ab\ncd\n','v$Vv~u','ab\ncd\n',(0,0)),
('abc\nxyz\nf\ng\n','vjjk2lyj1vd','abc\ng\n',(1,0)),
('abcde\n','r\tl.','\t\tcde\n',(0,7)),
('a\tbc\n','lv\x1b','a\tbc\n',(0,3)),
('a\tbc\n','lvd','abc\n',(0,1)),
('a\tbc\n','vly$p','a\tbca\t\n'),
('a\tbc\n','vld','bc\n'),
('a\tbc\n','v$h',None,(0,5)),
('abc\ndef\n','lv$d','adef\n',(0,1)),
('abc\ndef\n','lv$cX\x1b','aXdef\n',(0,1)),
('abc\ndef\n','lv$du\x12','adef\n',(0,1)),
('abc\ndef\n','lv$yP','abc\nbc\ndef\n'),
('abc\ndef\n','lv$~','aBC\ndef\n',(0,1)),
('abc\ndef\n','lv$>','    abc\ndef\n',(0,4)),
('abc\ndef\n','lv$<','abc\ndef\n',(0,0)),
('abc\ndef\n','v$l\x1b',None,(0,2)),
('abc\ndef\n','v$vx','ab\ndef\n'),
('abc\ndef\n','v$jhk',None,(0,2)),
('abc\ndef\n','v$jhkk\x1b',None,(0,2)),
('abc\ndef\n','v$jj\x1b',None,(1,2)),
('abc\ndef\n','v$:w\rx','ab\ndef\n'),
('a\n\nbc\n','jvcX\x1b','a\nXbc\n'),
('a\n\nbc\n','jvdp','a\nb\nc\n'),
('a\n\nbc\n','Gmakvdk\x60a',None,(1,0)),
('abc\n\n','yljvyP','abc\n\n'),
('abc\n','ddvyP','abc\n\n'),
('abc\n','ddvdP','abc\n\n'),
('abc\n','ddvcX\x1b','X\n'),
('ab\ncd\nef\n','lv$d.','aef\n'),
('ab\ncd\nef\n','lv$jd','aef\n'),
('abc\nx\nabcdef\n','2lvjj',None,(2,2)),
('abc\nx\nabcdef\n','v$jlj',None,(2,6)),
('abc\nx\nabcdef\n','v$jhj',None,(2,0)),
('abc\n','v99lhhd','c\n'),
('abc\n','v99ld','\n'),
])

passed=0
for case in cases:
    try:
        check(*case)
        passed+=1
    except Exception as error:
        print('FAIL',repr(case[:2])[:180],repr(error)[:320])
print('Advanced',passed,'/',len(cases))
assert passed==len(cases)
