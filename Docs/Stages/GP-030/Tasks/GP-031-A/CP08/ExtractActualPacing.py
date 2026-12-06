from pathlib import Path
import re,hashlib,datetime
p=Path(__file__).parent/'portable/tests'
log=Path('D:/PWGT/T04A05R01/MP128/host-UE.log').read_bytes()
assert hashlib.sha256(log).hexdigest()=='86680e93cac6d174bf62d8055bb99a19d236b8f312abbf46d14bbeec638e88bf'
rows=[];first=None
for line in log.decode('utf-8-sig',errors='replace').splitlines():
 if 'J3_INITIAL_PACE_SEND ' not in line:continue
 stamp=re.search(r'\[(\d{4}\.\d{2}\.\d{2}-\d{2}\.\d{2}\.\d{2}:\d+)\]',line)
 assert stamp
 t=datetime.datetime.strptime(stamp[1],'%Y.%m.%d-%H.%M.%S:%f')
 if first is None:first=t
 k={key:int(value) for key,value in re.findall(r'(\w+)=(-?\d+)',line)}
 assert k['serial']==1 and k['part']==0 and k['total']==13765 and k['reserve_bits']==3072
 rows.append([int(round((t-first).total_seconds()*1000)),k['offset'],k['bytes'],k['serialized_bits'],k['queued'],k['buffered'],k['packet_bound_bits']])
assert len(rows)==318 and sum(x[2] for x in rows)==12800 and rows[-1][0]==29407
(p/'MP128-actual-fragments.csv').write_text('ms,offset,bytes,serialized_bits,queued_bits,buffered_bits,packet_bound_bits\n'+'\n'.join(','.join(map(str,row)) for row in rows)+'\n')
print('Extracted exact 318 actual CP05 host-send rows; source SHA verified. Does not prove client received all.')
