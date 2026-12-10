import json
from pathlib import Path
p=Path(__file__).parent
records=json.loads((p/'retained-gameplay-evidence.json').read_text())
names={'GP040_AST_AP_START','GP040_VAULT11_MOTOR','GP040_NATIVE_CATCH_OFFER','GP040_NATIVE_MANTLE_OFFER','GP040_VERTICAL_SUCCESS_START','GP040_NATIVE_GRIP_CUTOVER','GP040_NATIVE_GRIP_CUTOVER_PIN','GP040_CATCH_ABORT','J3_CUTOVER_NP_ALIGNED','GP040_HANG_START','GP040_AST_AP_RELEASE_INTENT','GP040_BEAM_CONTRACT'}
for r in records:
 print('\n'+r['folder']+' '+str(r.get('status')),flush=True)
 for role,v in r.get('roles',{}).items():
  for o in v.get('observations',[]):
   if o['marker'] not in names:continue
   if o['marker']=='J3_CUTOVER_NP_ALIGNED' and not r['contract']=='C13':continue
   print(role,o['count'],o['first'].split('Display: ')[-1],flush=True)
   if o['count']>1 and o['marker'] in ('GP040_VAULT11_MOTOR','GP040_VERTICAL_MOTOR'):print('LAST',o['last'].split('Display: ')[-1],flush=True)
