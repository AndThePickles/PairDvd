"""Offline Hitachi GDR3120L analyzer. Run without arguments for a file picker."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

SIZE = 262144
BLOCK = 4096

# JungleFlasherEx df9df486, Form1.h. Revision sum -> build, stock MD5, LT+ MD5, version.
# Profiles map SHA-256 of invariant regions to the matching reference template.
REFERENCES = {
    0x2F0D9D76: ("0032", "058074454a168a18129d44c4b504ae51", "b0967f0c91d94983bdc491b584376164", "2.0"),
    0x1F90D17E: ("0036", "0de3e5f4a183ccad27b88c484770511e", "a7417f533673b4378d5899aa2703f80e", "2.0"),
    0x673151C9: ("0040", "c7ed7f4594262037abfc1dafd2319e02", "dbc02297fe8416c10d722e8febef3529", "2.0"),
    0xFC84038C: ("0046", "8d6a1b95ca4ec5862be291446264aae7", "7b4277d66791adefca382dda7776c3fb", "2.0"),
    0x10C5FD1: ("0047", "a784664c1e38cb928014c60aa0ddbf9e", "d0aa72da4a0663ba90dcd464ba70417f", "2.0"),
    0xB2CE9A7E: ("0058", "6c4fb9606c3594e061b09cb90629c149", "3a5b12f9570dea10d5fcceab8f866777", "2.0"),
    0xF14E0C6: ("0059", "8788995e164450f026f7bc0ac828e353", "eddd064142a0fc770bc6077e49de9791", "2.0"),
    0x2DF679D5: ("0078-4b00", "8b77fdc3478e8491da7b84a5225fd5d3", "8def3de4f7b43c49d5e2c70bbd7ca02f", "3.0"),
    0x9FC72E42: ("0078-4c30", "35cf4723847cdcb3e0fec8ec983058b5", "234f01b84a4c1114082e94ebacf856d5", "3.0"),
    0xC098682C: ("0078-4d20", "ec14386c45bcb8f2915a122c0b84ca73", "56633315e7ad292781dde92b9502682c", "3.0"),
    0x5857B477: ("0078-4e10", "7446249cfbd63642632e2481e0dc7b7d", "5851cf7254417842aa99e8fbdf741a29", "3.0"),
    0xA068C006: ("0079-4b00", "bb08e540dcabb44cb15551d10e6a4b03", "ca7d8743b2574f99121791ee3e09d3ed", "3.0"),
    0x30579292: ("0079-4c30", "53f8bb9c57b2e1f3d643adfe6fa3ff30", "ba28a150680f636fbde8e493def1a51c", "3.0"),
    0x3C24A460: ("0079-4d20", "df7bcaa6c29063e3da95800d7694d5d9", "a10b48a812341119e1b7b926151ce3d1", "3.0"),
    0xCAC9FAA7: ("0079-4e10", "a61fa8b34dfe21531d1428346d68149d", "f746451ff81bbf8546449223f9e88a10", "3.0"),
}
PROFILES = {
    "5e8842c753c2d8d8ddaa447a3a3cdb006b8db2a68b28a71182fcccd3d05a2c7c": "7b4277d66791adefca382dda7776c3fb",
    "afe86bca7095a01a747c7076c71481ef45ed026390e63a39b33d8ac7a3dc3f96": "8d6a1b95ca4ec5862be291446264aae7",
    "b975c918ce0fe00bd4b0cc956ef277398346e9f463fd4e960ba77cfbaffea02d": "8b77fdc3478e8491da7b84a5225fd5d3",
    "af781abea07e5f888deac77e2c5bb1b57d1820fd4cfe6fe18bf37c789d1adafe": "35cf4723847cdcb3e0fec8ec983058b5",
    "5db613ab3c3d03b677eda785d963a1f7622e7818e2e07b48ef70b0c415e4ba42": "ec14386c45bcb8f2915a122c0b84ca73",
    "a0909d6e4092745702d47a12dec66df03f8cd4e3d6eed843fcbdc451fa35a033": "7446249cfbd63642632e2481e0dc7b7d",
    "312b88b03feb8080f2cdc26d3b48ce161271f8ab2763dfd0bea2b687a52d8393": "bb08e540dcabb44cb15551d10e6a4b03",
    "a98337f18acf6b18b06581ce98a9b9a1cca3c073f1d15411ca4511ad72251947": "53f8bb9c57b2e1f3d643adfe6fa3ff30",
    "777cdf9e0e67e7b92a5de861c3cb2873989452d2e937c274c0488742eacc221b": "df7bcaa6c29063e3da95800d7694d5d9",
    "bdb584b94b7a25bec75d13614459eea4658272d3c8552d9c75c8416aeb5ca248": "a61fa8b34dfe21531d1428346d68149d",
}


def checksum(data, start, stop):
    return -sum(x[0] for x in struct.iter_unpack('<I', data[start:stop])) & 0xffffffff


def analyze(data):
    if len(data) != SIZE:
        raise ValueError(f"Expected {SIZE} bytes, received {len(data)}")
    # JF accumulates the previous word. The final loaded word is excluded.
    rev = checksum(data, 0xb000, 0x1affc)
    calc = checksum(data, 0x6000, 0x3e7fc)
    stored = struct.unpack_from('<I', data, 0x3e7fc)[0]
    status = 'DISABLED' if not stored else 'VALID' if stored == calc else 'INVALID'
    md5 = hashlib.md5(data, usedforsecurity=False).hexdigest()
    profile = hashlib.sha256(data[:0x4000]+data[0x5000:0x3e7fc]+data[0x3e800:]).hexdigest()
    identity = b'HL-DT-STDVD-ROM GDR3120L'
    pos = data.find(identity)
    raw = data[pos+len(identity):pos+len(identity)+4] if pos >= 0 else b''
    label = raw.decode('ascii') if len(raw)==4 and raw.isdigit() else 'UNKNOWN'
    build, stock, lt, version = REFERENCES.get(rev, ('UNKNOWN', None, None, None))
    family, evidence = 'UNKNOWN', 'No reference match'
    match = PROFILES.get(profile)
    if status == 'INVALID':
        evidence = 'Stored checksum mismatch'
    elif build == 'UNKNOWN' or label != build[:4]:
        evidence = 'Missing or conflicting revision evidence'
    elif md5 in (stock, lt) and (md5 not in PROFILES.values() or match == md5):
        family = 'STOCK' if md5 == stock else 'LT+ '+version
        evidence = 'Exact template MD5'
    elif match and match in (stock, lt):
        family = 'STOCK' if match == stock else 'LT+ '+version
        evidence = 'Code profile only (personalization and checksum word excluded)'
    return dict(classification=family, evidence=evidence, revision=build, embedded=label,
                revision_checksum=f'{rev:08X}', calculated=f'{calc:08X}',
                stored=f'{stored:08X}', checksum=status, md5=md5,
                sha256=hashlib.sha256(data).hexdigest())


def compare(a,b):
    if len(a)!=SIZE or len(b)!=SIZE:
        raise ValueError('Comparison requires two 256 KiB images')
    changes = []
    for i in range(0,SIZE,BLOCK):
        count = sum(x!=y for x,y in zip(a[i:i+BLOCK], b[i:i+BLOCK]))
        if count:
            region = 'Boot' if i<0x4000 else 'Parameters' if i<0x6000 else 'Main' if i<0x3e000 else 'Main/tail' if i==0x3e000 else 'Tail'
            changes.append(dict(sector=i//BLOCK, offset=f'0x{i:05X}', region=region, bytes=count))
    return dict(changed_bytes=sum(c['bytes'] for c in changes), changed_sectors=len(changes), changes=changes)


def report(paths):
    out = []
    for path in paths:
        with Path(path).open('rb') as f:
            data = f.read(SIZE+1)
        if len(data)>SIZE:
            raise ValueError(f'{Path(path).name} exceeds 256 KiB')
        row = dict(file=Path(path).name, **analyze(data))
        if out:
            row['versus_first'] = compare(first,data)
        else:
            first = data
        out.append(row)
    return out


def display(rows):
    lines = []
    for row in rows:
        lines.append(f"{row['file']}   |   {row['classification']}   |   {row['revision']}")
        for k,v in row.items():
            if k not in ('file','classification','revision','versus_first'):
                lines.append(f"  {k:20} {v}")
        if 'versus_first' in row:
            c = row['versus_first']
            lines.append(f"  vs {rows[0]['file']}   {c['changed_bytes']:,} bytes in {c['changed_sectors']}/64 blocks")
            for x in c['changes']:
                lines.append("  #{sector:02d}   {offset}   {region:12} {bytes:4d} changed".format(**x))
        lines.append('')
    return '\n'.join(lines)


def gui():
    import tkinter as tk
    from tkinter import filedialog, scrolledtext, ttk
    root = tk.Tk()
    root.title("PairDvd | Hitachi firmware analyzer")
    root.geometry("960x650")
    paths = []
    bar = ttk.Frame(root, padding=10)
    bar.pack(fill='x')
    box = scrolledtext.ScrolledText(root, font=('Consolas',11), wrap='word', padx=14, pady=12)
    box.pack(fill='both',expand=True)

    def show(text):
        box.configure(state='normal')
        box.delete('1.0','end')
        box.insert('1.0',text)
        box.configure(state='disabled')

    def choose(add):
        chosen = filedialog.askopenfilenames(title='Select comparison images') if add else [filedialog.askopenfilename(title='Select baseline image')]
        if not chosen or not chosen[0]:
            return
        selection = (paths[:1] if add else []) + list(chosen)
        try:
            text = display(report(selection))
        except (OSError,ValueError) as exc:
            paths.clear()
            compare_button.configure(state='disabled')
            show(str(exc))
            return
        paths[:] = selection
        compare_button.configure(state='normal')
        show(text)

    ttk.Button(bar,text='Open baseline',command=lambda: choose(False)).pack(side='left')
    compare_button=ttk.Button(bar,text='Compare files',command=lambda: choose(True),state='disabled')
    compare_button.pack(side='left',padx=10)
    ttk.Label(bar,text='Read only   |   256 KiB plaintext   |   4 KiB comparison blocks').pack(side='right')
    show('Open a Hitachi image first. Then select one or more files to compare against it.\n\nA reference match does not establish drive compatibility or pairing.')
    root.mainloop()


if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('images',nargs='*',help='Baseline followed by optional comparison images')
    parser.add_argument('--json',action='store_true')
    args=parser.parse_args()
    if args.images:
        try:
            rows=report(args.images)
        except (ValueError,OSError) as e:
            parser.error(str(e))
        print(json.dumps(rows,indent=2) if args.json else display(rows))
    elif args.json:
        parser.error('Provide at least one image for JSON')
    else:
        gui()
