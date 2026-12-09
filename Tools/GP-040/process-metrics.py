from pathlib import Path
import ctypes as C, ctypes.wintypes as W, json,time,sys,datetime
p=Path(sys.argv[1]);out=p/'process-metrics.jsonl'
assert p.is_dir() and not out.exists()
k=C.WinDLL('kernel32',use_last_error=True);ps=C.WinDLL('psapi',use_last_error=True)
class PMC(C.Structure):
 _fields_=[('cb',W.DWORD),('PageFaultCount',W.DWORD)]+[(s,C.c_size_t) for s in ('PeakWorkingSetSize','WorkingSetSize','QuotaPeakPagedPoolUsage','QuotaPagedPoolUsage','QuotaPeakNonPagedPoolUsage','QuotaNonPagedPoolUsage','PagefileUsage','PeakPagefileUsage','PrivateUsage')]
k.OpenProcess.argtypes=[W.DWORD,W.BOOL,W.DWORD];k.OpenProcess.restype=W.HANDLE
k.QueryFullProcessImageNameW.argtypes=[W.HANDLE,W.DWORD,W.LPWSTR,C.POINTER(W.DWORD)]
k.GetExitCodeProcess.argtypes=[W.HANDLE,C.POINTER(W.DWORD)]
k.GetProcessTimes.argtypes=[W.HANDLE,C.POINTER(W.FILETIME),C.POINTER(W.FILETIME),C.POINTER(W.FILETIME),C.POINTER(W.FILETIME)]
k.CloseHandle.argtypes=[W.HANDLE]
ps.GetProcessMemoryInfo.argtypes=[W.HANDLE,C.POINTER(PMC),W.DWORD]
def probe(pid):
 h=k.OpenProcess(0x1000|0x0010,False,pid)
 if not h:return None
 try:
  size=W.DWORD(32768);buf=C.create_unicode_buffer(size.value)
  if not k.QueryFullProcessImageNameW(h,0,buf,C.byref(size)):return None
  assert buf.value.lower().endswith('unrealeditor.exe'),(pid,buf.value)
  code=W.DWORD()
  if not k.GetExitCodeProcess(h,C.byref(code)) or code.value!=259:return None
  m=PMC();m.cb=C.sizeof(m)
  if not ps.GetProcessMemoryInfo(h,C.byref(m),m.cb):return None
  a,b,c,d=(W.FILETIME() for _ in range(4))
  assert k.GetProcessTimes(h,C.byref(a),C.byref(b),C.byref(c),C.byref(d))
  def f(x):return (x.dwHighDateTime<<32)+x.dwLowDateTime
  return dict(pid=pid,creation=f(a),private_bytes=m.PrivateUsage,working_set_bytes=m.WorkingSetSize,peak_working_set_bytes=m.PeakWorkingSetSize,page_faults=m.PageFaultCount,cpu_seconds=(f(c)+f(d))/1e7)
 finally:k.CloseHandle(h)
deadline=time.monotonic()+240;ident={}
with out.open('x') as file:
 while time.monotonic()<deadline and not (p/'runtime-result.json').exists():
  try:events=[json.loads(l) for l in (p/'events.jsonl').read_text().splitlines() if l.strip()]
  except (OSError,ValueError):time.sleep(1);continue
  rows={}
  for e in events:
   if e['event']!='LAUNCH':continue
   role=e['role'];sample=probe(e['pid'])
   if not sample:continue
   assert role not in ident or ident[role]==(sample['pid'],sample['creation'])
   ident[role]=(sample['pid'],sample['creation']);rows[role]=sample
  if rows:
   file.write(json.dumps(dict(utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),phase=events[-1]['event'],processes=rows))+'\n');file.flush()
  time.sleep(1)
print('process metrics done',str(out))
