from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
# 每次启动独立的伪终端，所有写文件操作都在临时目录中完成
def run(keys,folder,rows=24,cols=80):
    return subprocess.run([root/'vtemu/bin/vtemu','-l',str(rows),'-c',str(cols),'-x','30',root/'code'],cwd=folder,input=keys,stdout=subprocess.PIPE,timeout=20,check=True).stdout
# 按文件名顺序保留第十八题各次运行产生的文件
def basic():
    passed=0
    with tempfile.TemporaryDirectory() as folder:
        for file in sorted((root/'test/basic').glob('*.in')):
            result=run(file.read_bytes(),folder)
            expected=file.with_suffix('.ans').read_bytes()
            if result!=expected:
                print('FAIL',file.name,[(i,a,b) for i,(a,b) in enumerate(zip(result.splitlines(),expected.splitlines())) if a!=b][:3],len(result),len(expected))
                continue
            if file.stem.startswith('18-') or file.stem=='20':
                name='save' if file.stem=='20' else 'save2' if file.stem=='18-4' else 'save1'
                assert (Path(folder)/name).read_bytes()==file.with_suffix('.save.ans').read_bytes(),file.name
            passed+=1
    print('Basic',passed,'/ 24')
    assert passed==24
if __name__=='__main__':
    basic()
