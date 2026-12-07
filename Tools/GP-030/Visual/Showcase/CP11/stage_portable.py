from pathlib import Path
import shutil
p=Path(__file__).parent
inc=p/'Include/WorldField/Visual';inc.mkdir(parents=True,exist_ok=True)
for f in ['ShowcaseField.h','BackdropUE.h','ShowcaseUE.h']:
 shutil.copy2(p/f,inc/f)
donor=Path('D:/PWGT/T05A11R01/Stage/Plugins/AST_PWGv3/Source/AST_PWGv3')
local=Path('D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3')
for name in ['FieldStyle.h']:
 f=donor/'Public/WorldField/Visual'/name
 if not f.exists(): f=local/'Public/WorldField/Visual'/name
 shutil.copy2(f,inc/name)
print('STAGED',inc)
