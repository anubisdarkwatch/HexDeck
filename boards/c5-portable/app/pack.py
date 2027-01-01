"""Packs the web files, compressed, into a C header. Usage: pack.py <directory> <header>"""
import gzip, pathlib, sys
src, out = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
text = ['#pragma once', '// Made by app/build.sh: the browser app, gzip-compressed. Do not edit.', '#include <cstdint>', '']
for name, var in [('index.html', 'Page'), ('setup.html', 'Setup'), ('app.js', 'Script'), ('app.wasm', 'Program')]:
    data = gzip.compress((src / name).read_bytes(), 9, mtime=0)
    text.append(f'constexpr uint8_t {var}[] = {{')
    text += [','.join(str(b) for b in data[i:i + 64]) + ',' for i in range(0, len(data), 64)]
    text.append('};')
    print(f'{name}: {len(data)} bytes')
out.write_text('\n'.join(text) + '\n')
