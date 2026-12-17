import json
from pathlib import Path
import subprocess
import sys
import tempfile

exe = str(Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory(prefix='book test ') as tmp:
    path = Path(tmp) / '人物 数据.json'
    def run(*args, expect=0):
        p = subprocess.run([exe, '--file', str(path), *map(str, args)],
                           timeout=10, capture_output=True, text=True, encoding='utf-8')
        assert p.returncode == expect, (args, p.returncode, p.stdout, p.stderr)
        return json.loads(p.stdout)['characters'] if p.stdout and not expect else None
    assert run('list') == [] and not path.exists()
    a = run('add', '--name', '陆青', '--realm', '金丹', '--sect', '云岫', '--relations', '师姐：温澜', '--history', '下山\n归来')[0]
    b = run('add', '--name', '陆青', '--sect', '沧海')[0]
    assert a['id'] != b['id'] and run('list') == [a, b]
    assert run('list', '--query', '温澜') == [a]
    assert run('edit', b['id'], '--realm', '筑基')[0]['sect'] == '沧海'
    assert run('show', a['id']) == [a]
    prior = path.read_bytes()
    run('remove', a['id'], expect=2)
    run('edit', a['id'], '--name', '   ', expect=2)
    run('add', '--name', 'x', '--name', 'y', expect=2)
    run('edit', '15oops', '--name', 'x', expect=2)
    assert path.read_bytes() == prior
    out = Path(tmp) / '备份.json'
    run('export', out)
    assert out.read_bytes() == prior
    run('export', out, expect=1)
    run('remove', b['id'], '--confirm')
    assert run('list') == [a]
    writing = Path(str(path) + '.writing')
    writing.mkdir()
    before = path.read_bytes()
    run('edit', a['id'], '--name', '不能落盘', expect=1)
    assert path.read_bytes() == before and run('list') == [a]
    for data in [b'{', b'', b'{"version":999}', b'{"version":1,"next":1,"characters":[{}]}',
                 b'{"version":1,"version":2,"next":1,"characters":[]}']:
        path.write_bytes(data)
        run('add', '--name', 'no', expect=1)
        assert path.read_bytes() == data
    writing.rmdir()
    legacy = dict(version=1, next=3, characters=[{k:v for k,v in r.items() if k != 'tags'} for r in (a,b)])
    original = json.dumps(legacy, ensure_ascii=False).encode('utf-8')
    path.write_bytes(original)
    assert run('list') == [a,b] and path.read_bytes() == original
    writing.mkdir()
    run('edit', 2, '--tags', '主角', expect=1)
    assert path.read_bytes() == original
    writing.rmdir()
    assert Path(str(path)+'.v1.bak').read_bytes()==original
    run('edit', 2, '--tags', '主角，剑修,主角')
    updated = path.read_bytes()
    assert json.loads(updated)['version'] == 2 and Path(str(path)+'.v1.bak').read_bytes()==original
    assert run('show', 1) == [a] and run('show', 2)[0]['tags'] == '主角, 剑修'
    assert run('list', '--tag','剑') == []
    assert run('list', '--tag', '剑修', '--sect', '沧海', '--query', '陆青')[0]['id']==2
    run('edit', 2, '--tags', '主角, 剑修')
    assert path.read_bytes()==updated
    reversed_book = json.loads(updated)
    reversed_book['characters'].reverse()
    path.write_text(json.dumps(reversed_book), encoding='utf-8')
    assert run('show', 1)==[a] and run('show', 2)[0]['sect']=='沧海'
    path.write_bytes(original)
    backup=Path(str(path)+'.v1.bak')
    backup.write_bytes(b'unrelated backup')
    run('edit', 1, '--tags', 'new', expect=1)
    assert path.read_bytes()==original and backup.read_bytes()==b'unrelated backup'
    if len(sys.argv)>2:
        subprocess.run([sys.argv[2], 'editor.json'], cwd=tmp, timeout=10, check=True)
print('OK: identities, UTF-8, restart, search, edit, export, delete, write failure, corruption, migration, backup, exact filters, repeat edits')
