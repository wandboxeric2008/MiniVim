import os,pty,termios,select,re
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
# 【ADV】每个按键等下一帧绘制完成才继续，单独的退出键不会和下一个按键混淆
def check(initial,keys,expected=None,cursor=None,screen=None,quit_result=None):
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
            if keys=='vl':
                assert '\x1b[30;47m' in out and '\x1b[7m' not in out,out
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
('abc\nx\nabcdef\n','$vjlj',None,(2,5)),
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
('a b c\n','cwZ\x1bw.','Z Z c\n'),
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
passed=0
for case in cases:
    try:
        check(*case)
        passed+=1
    except Exception as error:
        print('FAIL',repr(case[:2]),repr(error))
print('Advanced',passed,'/',len(cases))
assert passed==len(cases)

