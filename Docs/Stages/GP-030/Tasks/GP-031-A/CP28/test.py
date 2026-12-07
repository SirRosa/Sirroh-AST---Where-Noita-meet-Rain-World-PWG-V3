from pathlib import Path
import shutil,json,hashlib,subprocess,sys
r=Path(__file__).parent;old=Path('D:/PWGT/A2CP27')
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def rep(s,a,b):
 assert s.count(a)==1,(a,s.count(a));return s.replace(a,b)
assert not (r/'src').exists()
shutil.copytree(old/'src',r/'src')
base=Path('Plugins/AST_PWGv3/Source/AST_PWGv3')
for a in (r/'Delta'/base).rglob('*'):
 if a.is_file():
  b=r/'src'/a.relative_to(r/'Delta'/base);b.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(a,b)
t=r/'tests';t.mkdir()
s=(old/'tests/F5ColdReplicaCP27.cpp').read_text()
s=rep(s,'[](std::function<void()> job){job();return true;}','[](std::function<void()> job){std::thread(std::move(job)).detach();return true;}')
s=rep(s,' CHECK(durable.beginReplay(access,initial,&expected)==Q::Status::Ok);\n auto trusted=durable.inspect(access,&expected);',''' CHECK(!durable.queueVerifiedReplay(S::Access::Client,initial,expected,first,budget));
 CHECK(durable.queueVerifiedReplay(access,initial,expected,first,budget));
 CHECK(!durable.queueVerifiedReplay(access,initial,expected,first,budget));
 CHECK(!durable.replaying()&&!durable.readyForAdmission()&&!durable.nextReplay());
 const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(30);
 std::optional<Q::Recovery> opened;
 while(!(opened=durable.pollVerifiedReplay())){
   CHECK(std::chrono::steady_clock::now()<deadline);
   CHECK(!durable.readyForAdmission()&&!durable.nextReplay());
   std::this_thread::sleep_for(std::chrono::milliseconds(1));
 }
 auto trusted=*opened;
 CHECK(durable.replaying()&&!durable.readyForAdmission()&&durable.nextReplay());
 std::cout<<"CP28_ASYNC_OPEN_PASS side="<<side<<" owner_poll_only=1 client_denied=1"<<std::endl;''')
s=rep(s,'CHECK(runtime.begin(1,1,id.origin));','CHECK(runtime.begin(1,1,id.origin));\n CHECK(!runtime.initialReady());')
(t/'F5ColdReplicaCP28.cpp').write_text(s)
(t/'F5ColdReplicaCP28.cmd').write_text((old/'tests/F5ColdReplicaCP27.cmd').read_text().replace('F5ColdReplicaCP27','F5ColdReplicaCP28'))
q=subprocess.run(['cmd','/d','/c',str(t/'F5ColdReplicaCP28.cmd')],cwd=t);assert q.returncode==0
for side,first,budget in [(128,5047,6104),(256,4661,6079)]:
 src=Path('D:/PWGT/A17R01')/('VJournal'+str(side))/'F5-Isolated/TerrainJournal'
 dest=r/('journal'+str(side));shutil.copytree(src,dest)
 before={f.name:sha(f) for f in src.iterdir()}
 assert before=={f.name:sha(f) for f in dest.iterdir()}
 q=subprocess.run([str(t/'F5ColdReplicaCP28.exe'),str(dest),str(side),str(first),str(budget),str(Path('D:/PWGT/A2CP26')/('witness'+str(side)+'.txt'))],cwd=t)
 assert q.returncode==0
 assert before=={f.name:sha(f) for f in src.iterdir()}=={f.name:sha(f) for f in dest.iterdir()}
 print('CP28_WAL_UNCHANGED',side,flush=True)
