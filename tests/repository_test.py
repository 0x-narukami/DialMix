"""Check the exact source distribution without accessing the network."""
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from urllib.parse import unquote
from xml.etree import ElementTree

import yaml
from markdown_it import MarkdownIt

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / 'packaging'))
from repository import files
from publish import required, rpm, version

names = set(files())
md = MarkdownIt().enable('table')


def read(name):
    return (root / name).read_text(encoding='utf-8')


def metadata():
    data = json.loads(read('codemeta.json'))
    assert data['license'] == 'https://spdx.org/licenses/MIT.html'
    assert data['copyrightHolder']['name'] == 'narukami'
    assert 'Copyright (c) 2026 narukami' in read('LICENSE')
    assert [a['name'] for a in data['author']] == ['ChatGPT (OpenAI)', 'narukami']
    assert re.search(r'^License:\s+MIT$', read('packaging/dialmix.spec'), re.M)
    assert 'License: MIT' in read('packaging/release.py')
    assert 'SPDX-License-Identifier: MIT' in read('src/DialMix.rc')
    for lang in ('en', 'ru'):
        notes = read('docs/releases/' + version.removesuffix('.0') + '.' + lang + '.md')
        for asset in required + [rpm]:
            assert asset in notes, asset
    en, ru = read('README.md'), read('README.ru.md')
    for doc, section in [(en, 'Authors'), (ru, 'Авторы')]:
        assert '[![MIT License](assets/license.svg)](LICENSE)' in doc
        authors = doc.split('## ' + section + '\n')[1].split('## ')[0]
        assert authors.index('1. **ChatGPT (OpenAI)**') < authors.index('2. **narukami**')
        assert len(re.findall(r'^\d+\. ', authors, re.M)) == 2
    assert en.count('\n## ') == ru.count('\n## ')
    def examples(doc):
        return [[line for line in token.content.splitlines() if not line.startswith('#')]
                for token in md.parse(doc) if token.type == 'fence']
    assert examples(en) == examples(ru)
    for lang, doc in [('en', en), ('ru', ru)]:
        linked = set(re.findall(r'docs/screenshots/[\w-]+\.png', doc))
        assert linked == {p for p in names if p.endswith('-' + lang + '.png')}
        assert len(linked) >= 10


def links():
    count = 0
    for name in sorted(p for p in names if p.endswith('.md')):
        doc = read(name)
        urls = re.findall(r'<img\s+src="([^"]+)"', doc)
        for token in md.parse(doc):
            for part in token.children or ():
                if part.type in ('link_open', 'image'):
                    urls.append(part.attrGet('href') or part.attrGet('src'))
        for url in urls:
            if url.startswith('https://') or url in ('../../releases', '../../issues/new/choose'):
                continue
            path, _, anchor = unquote(url).partition('#')
            dest = ((root / name).parent / path).resolve().relative_to(root).as_posix() if path else name
            assert dest in names, (name, url)
            if anchor:
                headings = re.findall(r'^#+ (.+)$', read(dest), re.M)
                assert anchor in [re.sub(r'[^\w -]', '', h.lower()).replace(' ', '-') for h in headings], url
            count += 1
    print(count, 'local links and section anchors OK')


def workflow():
    config = yaml.load(read('.github/workflows/build.yml'), Loader=yaml.BaseLoader)
    assert set(config['on']) == {'push', 'pull_request', 'workflow_dispatch'}
    assert config['permissions'] == {'contents': 'read'}
    build, release = (config['jobs'][j] for j in ('build', 'release'))
    assert {os.split('-')[0] for os in build['strategy']['matrix']['os']} == {'ubuntu', 'windows'}
    assert release['needs'] == 'build' and release['permissions'] == {'contents': 'write'}
    assert "github.event_name == 'push'" in release['if'] and 'refs/tags/v' in release['if']
    for job in (build, release):
        for step in job['steps']:
            if 'uses' in step:
                assert re.fullmatch(r'actions/[\w-]+@v\d+', step['uses'])
            if 'run' in step and step.get('shell', 'bash') == 'bash':
                subprocess.run(['bash', '-n'], input=step['run'], text=True, check=True)
    for form, fields in [('bug_report', 'version os interface problem steps expected actual evidence'),
                         ('feature_request', 'problem proposal alternatives')]:
        data = yaml.safe_load(read('.github/ISSUE_TEMPLATE/' + form + '.yml'))
        ids = [row['id'] for row in data['body'] if 'id' in row]
        assert len(ids) == len(set(ids)) and set(fields.split()) <= set(ids)
    print('Workflow structure, shell syntax and issue fields OK')


def source_hygiene():
    sensitive = re.compile(
        rb'gh[pousr]_[0-9a-zA-Z]{30,}|github_pat_[\w]{30,}|AKIA[A-Z0-9]{16}|'
        rb'-----BEGIN (?:OPENSSH |RSA |EC |DSA )?PRIVATE KEY-----|'
        rb'(?:password|api_key|access_token)\s*[:=]\s*["\x27][^"\x27\r\n]{6,}["\x27]|'
        rb'[a-z]:[\\/]+users[\\/]+[\w.-]+[\\/]|/(?:home|Users)/[\w.-]+/|/workspace/scratch/[\w-]+',
        re.I)
    for name in sorted(names):
        data = (root / name).read_bytes()
        assert not sensitive.search(data), 'Review sensitive data in ' + name
        assert not name.endswith(('.dll', '.exe', '.so', '.zip', '.log', '.tmp', '.deb', '.rpm'))
        if name.endswith('.svg'):
            svg = ElementTree.fromstring(data)
            for tag in svg.iter():
                assert not tag.tag.endswith(('script', 'foreignObject', 'image'))
                assert all(not k.endswith('href') or v.startswith('#') for k, v in tag.attrib.items())
        if name.endswith('.png'):
            assert data.startswith(b'\x89PNG\r\n\x1a\n') and b'eXIf' not in data
        elif not name.endswith('.ico'):
            data.decode('utf-8')
    with tempfile.TemporaryDirectory() as work:
        subprocess.run(['git', 'init', '-q', work], check=True)
        Path(work, '.gitignore').write_text(read('.gitignore'))
        def ignored(paths):
            result = subprocess.run(['git', '-c', 'core.excludesFile=/dev/null', 'check-ignore',
                                     '--no-index', '--stdin'], cwd=work, text=True,
                                    input='\n'.join(paths) + '\n', capture_output=True)
            assert result.returncode in (0, 1), result.stderr
            return set(result.stdout.splitlines())
        assert not ignored(names)
        unwanted = {'build/setup.exe', 'dist/release.zip', 'src/i18n_data.h', '.env',
                    'state.json', 'user-icons/app.png', 'linux/libdialmix.so', 'build/temp.o',
                    'src/themes.h', 'src/vectors.h', 'keys.pem', 'debug.log', 'dump.dmp'}
        assert ignored(unwanted) == unwanted
    print(len(names), 'source files checked, ignore rules OK')


if __name__ == '__main__':
    metadata()
    links()
    workflow()
    source_hygiene()
