import os, glob, datetime

base = r"d:\AI\kiro项目\VTX\VTXPlugin\bin"
dlls = glob.glob(os.path.join(base, "**", "VTXPlugin.dll"), recursive=True)
if dlls:
    for d in dlls:
        t = os.path.getmtime(d)
        print(f"{d}\n  修改时间: {datetime.datetime.fromtimestamp(t)}")
else:
    print("未找到 VTXPlugin.dll，列出 bin 目录：")
    for root, dirs, files in os.walk(base):
        for f in files:
            print(os.path.join(root, f))
