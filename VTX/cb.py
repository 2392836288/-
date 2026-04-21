import shutil, subprocess, os, datetime, zipfile

base = os.path.dirname(os.path.abspath(__file__))

for proj in ["VTXLib", "VTXPlugin"]:
    for d in ["obj", "bin"]:
        p = os.path.join(base, proj, d)
        if os.path.exists(p):
            shutil.rmtree(p)
            print(f"cleaned {p}")

result = subprocess.run(
    ["dotnet", "build", "VTXPlugin/VTXPlugin.csproj", "-c", "Release"],
    cwd=base, capture_output=True, text=True, encoding="utf-8"
)
print(result.stdout)
print(result.stderr)

# ── 编译成功后整理输出目录 ──
if result.returncode == 0:
    src_dir = os.path.join(base, "VTXPlugin", "bin", "Release", "net9.0-windows")
    out_dir = os.path.join(base, "VTXPlugin", "bin", "Release", "VTXPlugin")
    os.makedirs(out_dir, exist_ok=True)

    keep = {"VTXPlugin.dll", "VTXLib.dll", "Newtonsoft.Json.dll", "System.IO.Ports.dll"}
    for f in keep:
        src = os.path.join(src_dir, f)
        if os.path.exists(src):
            shutil.copy2(src, os.path.join(out_dir, f))

    # 删除原始编译目录
    shutil.rmtree(src_dir, ignore_errors=True)
    print(f"[输出] 已整理到 VTXPlugin/bin/Release/VTXPlugin/")

# ── 编译成功后备份 ──
if result.returncode == 0:
    ts = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    backup_dir = os.path.join(base, "backups")
    os.makedirs(backup_dir, exist_ok=True)
    zip_path = os.path.join(backup_dir, f"backup_{ts}.zip")

    dll_src = os.path.join(base, "VTXPlugin", "bin", "Release", "net9.0-windows", "VTXPlugin.dll")

    # 收集所有 .cs 源文件
    cs_files = []
    for proj in ["VTXLib", "VTXPlugin"]:
        proj_dir = os.path.join(base, proj)
        for root, dirs, files in os.walk(proj_dir):
            # 跳过 obj/bin
            dirs[:] = [d for d in dirs if d not in ("obj", "bin")]
            for f in files:
                if f.endswith(".cs"):
                    cs_files.append(os.path.join(root, f))

    with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED) as zf:
        # 打包 .cs 文件，保留相对路径
        for cs in cs_files:
            arcname = os.path.relpath(cs, base)
            zf.write(cs, arcname)
        # 打包 DLL
        if os.path.exists(dll_src):
            zf.write(dll_src, "VTXPlugin.dll")

    print(f"[备份] 已保存到 backups/backup_{ts}.zip（{len(cs_files)} 个源文件 + DLL）")
else:
    print("[备份] 编译失败，跳过备份")
