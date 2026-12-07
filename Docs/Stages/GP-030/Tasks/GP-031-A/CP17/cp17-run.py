from pathlib import Path
import subprocess as S,sys
p=Path(__file__).parent
exe=p/'StyleEntryCP17.exe'
print(exe,exe.exists(),flush=True)
q=S.run([str(exe),(p/'cp17-ppm-path.txt').read_text()],cwd=p,stdout=S.PIPE,stderr=S.STDOUT)
(p/('style-entry-cp17-'+sys.argv[1]+'.log')).write_bytes(q.stdout)
print(q.stdout.decode(errors='replace'),flush=True)
sys.exit(q.returncode)
