import ast
from pathlib import Path
for f in Path(__file__).parent.glob('*.py'):
    ast.parse(f.read_text(encoding='utf-8'), filename=str(f))
    print('PY_SYNTAX_PASS', f.name)
