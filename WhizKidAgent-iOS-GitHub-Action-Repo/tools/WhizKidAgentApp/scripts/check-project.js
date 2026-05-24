const fs = require("fs");
const path = require("path");

const root = path.resolve(__dirname, "..");
const required = [
  "App.js",
  "NativeApp.js",
  "src/api.js",
  "src/storage.js",
  "src/screens/AgentLoginScreen.js",
  "src/screens/AgentHomeScreen.js",
  "src/screens/AgentCreateScreen.js",
  "src/screens/AgentCardsScreen.js",
  "src/screens/AgentWalletScreen.js",
  "src/screens/AgentSettingsScreen.js",
  "app.json",
  "android/app/src/main/res/values/strings.xml",
  "scripts/build-apk.ps1"
];

const missing = required.filter((file) => !fs.existsSync(path.join(root, file)));
if (missing.length) {
  console.error(`Missing files:\n${missing.join("\n")}`);
  process.exit(1);
}

const filesToScan = [
  "NativeApp.js",
  "src/api.js",
  "src/components/Primitives.js",
  "src/screens/AgentLoginScreen.js",
  "src/screens/AgentHomeScreen.js",
  "src/screens/AgentCreateScreen.js",
  "src/screens/AgentCardsScreen.js",
  "src/screens/AgentWalletScreen.js",
  "src/screens/AgentSettingsScreen.js"
  ,"app.json"
  ,"android/app/src/main/res/values/strings.xml"
];

const mojibake = /[�]|鍙|绔|楼|浠|绠|€\?/;
for (const file of filesToScan) {
  const text = fs.readFileSync(path.join(root, file), "utf8");
  if (mojibake.test(text)) {
    console.error(`Possible mojibake in ${file}`);
    process.exit(1);
  }
}

console.log("WhizKid agent app project check passed.");
