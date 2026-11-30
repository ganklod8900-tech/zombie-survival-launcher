from pathlib import Path
import sqlite3, json
ROOT=Path(__file__).resolve().parents[1]
# sqlite3.complete_statement keeps the trigger body intact.
statements=[]; buffer=''
for line in (ROOT/'schema.sql').read_text().splitlines():
    buffer+=line+'\n'
    if sqlite3.complete_statement(buffer):
        statements.append(buffer.strip()); buffer=''
assert not buffer.strip()
out=['// Generated from schema.sql; run tools/schema_codegen.py after editing.','stock bool:Storage_Migrate() {','    if (!SQL("BEGIN IMMEDIATE;")) return false;']
for statement in statements:
    out.append('    if (!SQL('+json.dumps(' '.join(statement.split()))+')) return Rollback();')
out+=['    if (!SQL("COMMIT;")) return Rollback();','    return true;','}']
(ROOT/'gamemodes/modules/schema.inc').write_text('\n'.join(out)+'\n')
