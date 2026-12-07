from pathlib import Path
import subprocess as S,sys
p=Path(__file__).parent
q=S.run(['cmd','/d','/c',str(p/'StyleEntryCP17.cmd')],cwd=p,stdout=S.PIPE,stderr=S.STDOUT)
(p/'style-entry-cp17-final-build.log').write_bytes(q.stdout)
print('COMPILER_EXIT',q.returncode,q.stdout.decode(errors='replace'),flush=True)
assert q.returncode==0
q=S.run([sys.executable,str(p/'cp17-run.py'),'final'],cwd=p)
sys.exit(q.returncode)
