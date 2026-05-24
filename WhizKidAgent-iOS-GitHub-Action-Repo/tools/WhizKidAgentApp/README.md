# WhizKid 代理端 App

这是给代理使用的移动端 App，对应网页：

- `https://www.whizkid.online/agent/ui`
- `https://www.whizkid.online/agent-my-cards.html`

默认接口固定为 `https://api.whizkid.online:8443`，正常界面不会要求代理填写服务器地址。登录后请求会带 `x-agent-token`。

## 功能

- 代理 Token 登录
- 首页余额、状态、最近流水
- 代理开卡，生成后自动复制卡密
- 我的卡密查询、分页、复制、导出、封禁、解封、重置设备、删除、清理过期
- 钱包流水分页
- 网络自检和生物识别锁定

## Android 打包

```powershell
npm run check
.\scripts\build-apk.ps1
```

输出：

```text
dist\WhizKidAgent-android.apk
```

## iOS

这套 React Native 代码可以复用到 iOS。iOS 需要 macOS/Xcode 或 EAS 云构建生成 IPA，之后再使用你的证书、描述文件或全能签类工具安装。
