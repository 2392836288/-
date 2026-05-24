# iOS 未签名 IPA 构建

这个流程用于“先构建 IPA，再交给全能签签名安装”。

## 结论

- Windows 本机不能直接编译 iOS 真机 IPA。
- GitHub Actions 的 macOS runner 或一台 Mac 可以构建 `unsigned.ipa`。
- `unsigned.ipa` 不能直接装 iPhone，需要全能签、SideStore、AltStore、SignTools 或其他证书服务重签。

## GitHub Actions

在 GitHub 仓库页面进入 `Actions`，手动运行 `WhizKid Agent iOS Unsigned IPA`。

如果当前本地仓库还没有推到 GitHub，可以先执行：

```powershell
cd D:\AI\WhizKidApp\tools\WhizKidAgentApp
powershell -ExecutionPolicy Bypass -File .\scripts\prepare-ios-github-action.ps1 -RemoteUrl https://github.com/你的账号/你的仓库.git
```

构建完成后下载 artifact：

```text
WhizKidAgent-iOS-unsigned-ipa
```

里面会有：

```text
WhizKidAgent-ios-版本号-unsigned.ipa
```

把这个 IPA 上传到全能签重签即可。

## Mac 本地构建

```bash
cd tools/WhizKidAgentApp
npm ci
npm run ios:unsigned-ipa
```

输出目录：

```text
tools/WhizKidAgentApp/dist-ios/
```
