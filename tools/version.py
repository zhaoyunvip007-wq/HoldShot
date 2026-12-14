import sys, re, plistlib
from pathlib import Path
v=Path("VERSION").read_text().strip()
if not re.fullmatch(r"[0-9]+[.][0-9]+[.][0-9]+",v): raise ValueError("VERSION")
a,b,c=map(int,v.split("."))
build=a*10000+b*100+c
def sync(name, pairs):
    file=Path(name)
    text=file.read_text(encoding="utf8")
    new=text
    for pattern,value in pairs:
        new,n=re.subn(pattern,lambda m:m[1]+value,new)
        if not n: raise ValueError((name,pattern))
    if "--check" in sys.argv:
        if text!=new: raise ValueError(f"{name} does not match VERSION")
    else: file.write_bytes(new.encode())
sync("windows/icon.rc",[(r"((?:FILE|PRODUCT)VERSION )([0-9,]+)",v.replace(".",",")+",0"),(r'(VALUE "(?:File|Product)Version", ")[0-9.]+',v)])
sync("windows/launch.manifest",[(r'(name="HoldShot.Win" version=")[0-9.]+',v+".0")])
sync("windows/app.cpp",[(r"(buildNumber=)[0-9]+",str(build))])
sync("windows/ui.h",[(r'(L")[0-9]+[.][0-9]+[.][0-9]+',v)])
sync("macos/Info.plist",[(r"(CFBundleShortVersionString</key><string>)[0-9.]+",v),(r"(CFBundleVersion</key><string>)[0-9]+",str(build))])
print("HoldShot",v)
