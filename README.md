# vcam-rootless v0.2 — Dopamine 虚拟相机插件

用预置视频替换相机画面。rootless（Dopamine / ElleKit）专用，无管理 App，放文件即生效。

---

## v0.2 相对 v0.1 修了什么

v0.1 装上去基本没反应，原因有两个致命 bug，v0.2 全部修掉：

| # | v0.1 的问题 | 后果 | v0.2 的处理 |
|---|---|---|---|
| 1 | 代理对象只传给 `%orig`，没有强引用 | `setSampleBufferDelegate:` 返回后 proxy 立刻释放，回调打到野指针 | `objc_setAssociatedObject` 挂在 output 上强持有 |
| 2 | 读回 delegate 用的是 `-delegate` | `AVCaptureVideoDataOutput` 没有这个 selector，hook 不生效甚至造出空方法 | 改成 `-sampleBufferDelegate`，并把真身还回去 |
| 3 | 一律输出 BGRA | App 若 `videoSettings` 指定 420v，按 420v 读 BGRA → 花屏/丢帧 | 跟随真实帧的像素格式，渲染进同格式的 pool |
| 4 | 来一帧取一帧 | 源 24fps / 相机 30fps 时越播越快 | 按挂钟时间映射到源视频对应时刻 |
| 5 | 只挂 dataOutput | 只用预览层的 App（扫码、部分 SDK）完全没变 | 预览层再盖一层 `AVPlayerLayer` |
| 6 | 解码尺寸强设宽高 | 竖屏视频被压扁 | 只缩不放，且按源自身宽高比 |
| 7 | 拍照/录像不管 | 拍下来还是真人 | 拍照换静帧、录像整段落盘后替换 |

## 四层接管

| 层 | Hook 点 | 覆盖场景 | 开关 |
|---|---|---|---|
| ① 帧流 | `-[AVCaptureVideoDataOutput setSampleBufferDelegate:queue:]` | 视频通话、直播、扫码取流 | `Enabled` |
| ② 预览层 | `-[AVCaptureVideoPreviewLayer layoutSublayers]` | 只用预览层、没有 dataOutput 的 App | `ReplacePreview` |
| ③ 拍照 | `-[AVCapturePhoto fileDataRepresentation]` | 拍照、静默抓拍 | `ReplacePhoto` |
| ④ 录像 | `-[AVCaptureFileOutput startRecordingToOutputFileURL:recordingDelegate:]` | 录完落盘的那段视频 | `ReplaceMovieFile` |

帧流的 PTS / duration / 像素格式全部沿用真实帧，不改时间轴、不改格式 —— 这是不被"帧时间戳异常"丢帧的关键。

## 编译（Windows 主机 → WSL2 Ubuntu）

最省事：Windows 上直接跑 `build-windows.ps1`（前提：装过一次 WSL Ubuntu）

```powershell
powershell -ExecutionPolicy Bypass -File .\build-windows.ps1
# 产物落在 .\packages\*.deb
```

没有 WSL 的话先以管理员身份 `wsl --install -d Ubuntu`，重启一次。

手动版：

```bash
sudo apt update && sudo apt install -y git make clang perl libssl-dev \
    libplist-dev libpng-dev libjpeg-dev libtiff-dev libwebp-dev liblcms2-dev \
    libzstd-dev liblzma-dev libcurl4-openssl-dev zlib1g-dev fakeroot
git clone --recursive https://github.com/theos/theos.git ~/theos
curl -L https://github.com/theos/sdks/archive/master.tar.gz | tar xz -C /tmp
mv /tmp/sdks-master/* ~/theos/sdks/

export THEOS=~/theos
cd /mnt/c/Users/Administrator/Documents/deepseek-harness/default-workspace/vcam-rootless
bash build.sh          # 等价于 make clean && make package FINALPACKAGE=1
# 产物: packages/com.zd.vcamrootless_0.2.0_iphoneos-arm64.deb
```

没有 Linux 环境：推到 GitHub，`.github/workflows/build.yml` 会在 Actions 里出包，下 artifact 里的 deb 即可。

## 装到手机（逐步）

前提：Dopamine 已越狱（rootless），Sileo 里 `ElleKit` 就位（Dopamine 自带）；走 ssh 的话再装 `OpenSSH`。

### 1. 出 deb

```bash
# WSL2
cd /mnt/c/Users/Administrator/Documents/deepseek-harness/default-workspace/vcam-rootless
bash build.sh
ls -lh packages/*.deb
```

没 Linux：`git push` → GitHub Actions → 下载 artifact。

### 2. 传到手机

| 方式 | 操作 |
|---|---|
| scp（Win10+ 自带 OpenSSH） | `scp packages/*.deb root@<手机IP>:/var/mobile/Documents/`，密码默认 `alpine` |
| Filza WebDAV | Filza → 设置 → Web Server，浏览器打开它显示的地址上传到 `/var/mobile/Documents` |
| 爱思助手 | 文件管理 → `/var/mobile/Documents` 直接拖进去 |

### 3. 安装

```bash
ssh root@<手机IP>
/var/jb/usr/bin/dpkg -i /var/mobile/Documents/com.zd.vcamrootless_0.2.0_iphoneos-arm64.deb
```

Filza 里点 deb → 安装，效果一样。装完确认落地：

```bash
ls /var/jb/Library/MobileSubstrate/DynamicLibraries/ | grep vcam
# vcamrootless.dylib
# vcamrootless.plist
```

### 4. 把目标 App 加进注入过滤器

编辑 `/var/jb/Library/MobileSubstrate/DynamicLibraries/vcamrootless.plist`，在 `Filter → Bundles` 里加目标 App 的 bundle id（Filza 看 App 的 `Info.plist` → `CFBundleIdentifier`）。

改完 respring 即可，**不用重新打包**：

```bash
killall -9 SpringBoard
```

### 5. 重开目标 App

注入只发生在进程启动时，装完不杀 App 等于没装。

### 6. 放素材

插件跑在目标 App 的**自己的沙盒**里（跨沙盒读 `/var/mobile/Media` 在多数引导下会被拒，这是 iOS 沙盒机制），素材放这些位置，按顺序找，第一个命中就用：


```
/var/mobile/Containers/Data/Application/<App-UUID>/tmp/vcam.mp4
/var/mobile/Containers/Data/Application/<App-UUID>/Documents/vcam.mp4
/var/mobile/Containers/Data/Application/<App-UUID>/Library/Caches/vcam.mp4
/var/mobile/Media/VCam/vcam.mp4                （引导放开读权限时可用）
/var/mobile/Library/VCam/vcam.mp4
```

静图模式（没有 mp4 时自动降级，用于拍照替换 / 定格画面）：同名目录下 `vcam.jpg` / `vcam.jpeg` / `vcam.png`。

找 UUID：Filza 进 `Containers/Data/Application/`，逐个看 `iTunesMetadata.plist` 里的 `itemName` 对上 App。

**素材规格**：H.264 / HEVC，≤1080p，30fps，时长随意（循环由插件处理）。
4K 源会把内存顶上去（每帧 BGRA 约 33MB），不建议。

### 7. 验证到底装上没有

不看日志也能判断：启动目标 App 后，它自己的容器里会多出一个文件

```
/var/mobile/Containers/Data/Application/<App-UUID>/Library/Preferences/com.zd.vcamrootless.plist
```

有 → 注入成功（这是插件首次加载自动生成的默认配置）。
没有 → 注入没发生，回去查第 4 步的 bundle id、ElleKit 是否在运行、App 有没有真的重开。

要看日志：

```bash
idevicesyslog | grep vcam
# [vcam] v0.2 注入 com.ss.iphone.ugc.Aweme (enabled=1)
# [vcam] 视频源 /var/mobile/Containers/.../tmp/vcam.mp4
# [vcam] 载入 ... 时长 12.40s
```

## 卸载

```bash
/var/jb/usr/bin/dpkg -r com.zd.vcamrootless
killall -9 SpringBoard
```

## 配置

首次启动插件会自己生成一份默认配置：

```
/var/mobile/Containers/Data/Application/<App-UUID>/Library/Preferences/com.zd.vcamrootless.plist
```

也可以放越狱域（优先级更高）：

```
/var/mobile/Library/Preferences/com.zd.vcamrootless.plist
/var/jb/var/mobile/Library/Preferences/com.zd.vcamrootless.plist
```

改完**切后台再回前台**即生效（插件监听 `UIApplicationDidBecomeActiveNotification` 重读）。

| 键 | 类型 | 默认 | 说明 |
|---|---|---|---|
| `Enabled` | bool | YES | 总开关 |
| `Mirror` | bool | NO | 左右翻转（前置自拍常见需求） |
| `Loop` | bool | YES | 循环；NO 时播完定格最后一帧 |
| `Orientation` | int | 0 | 0=跟随 connection，1/3/6/8=强制 EXIF 旋转 |
| `FitMode` | int | 0 | 0=铺满裁切，1=完整显示+黑边 |
| `ReplacePreview` | bool | YES | 预览层是否也盖 |
| `ReplacePhoto` | bool | YES | 拍照是否换静帧 |
| `ReplaceMovieFile` | bool | NO | 录像是否整段替换（默认关，容易和 App 自己的裁剪/压缩流程打架） |
| `AllowBundles` | array | [] | 非空时只在这些 bundle 里生效 |
| `DenyBundles` | array | [] | 黑名单，优先于 Allow |
| `VideoPath` | string | "" | 绝对路径覆盖，非空且存在时优先 |

生效的 App 名单在 `vcamrootless.plist` 的 `Filter → Bundles` 里，加目标 App 的 Bundle ID 后重新打包安装（这个是注入过滤器，跑起来再改没用）。

## 调试

```bash
# 插件自己的日志
idevicesyslog | grep vcam
#   [vcam] v0.2 注入 com.ss.iphone.ugc.Aweme (enabled=1)
#   [vcam] 载入 .../tmp/vcam.mp4 时长 12.40s
#   [vcam] 预览层接管 .../tmp/vcam.mp4

# 编译前先确认目标 App 走哪个接口
frida -U -f <bundleId> -l check.js
```

`check.js` 会统计 15 秒内各接口的调用次数：帧流有数 → ①生效；只有预览层 → ②生效；两个都没有 → 该 App 没直接用 AVFoundation 摄像头。

## 调参 / 常见问题

| 现象 | 改法 |
|---|---|
| 装了没反应 | 先看 syslog 有没有 `[vcam] 注入`；没有就是过滤器没加对 bundle id |
| 有日志但画面没变 | `check.js` 看是不是只走预览层 → 确认 `ReplacePreview=YES` |
| 画面横竖颠倒 | 配置 `Orientation` 依次试 1 / 3 / 6 / 8 |
| 画面被裁掉太多 | `FitMode` 改 1 |
| 前后摄像头都是同一段 | 正常，插件不区分镜头；要区分得按 `connection.inputPort` 再拆一层 |
| 播得比原视频快/慢 | 已按挂钟映射，偏差 >0.25s 才重开 reader；仍异常看素材是否是 VFR |
| 卡顿掉帧 | 素材降到 720p；`vcamrootless_CFLAGS` 加 `-O2` 已有，别加 `-g` |
| 内存告警被杀 | 素材 4K 或时长极长，换 1080p |

## 边界

- 微信 / 抖音这类会校验帧时间戳、相机元数据；本工程沿用真实 PTS，但**不保证**所有版本都不丢帧
- 人脸核验 SDK 常直接读 ISP metadata / 走 `AVCaptureMetadataOutput` 或独立 XPC 进程，不在本 hook 覆盖范围
- FaceTime、系统相机 App 走 `avconferenced` / 独立进程，注入不到，需另做 SpringBoard 侧处理
- 只换画面不换声音
- 仅用于自有设备的开发调试 / 授权测试
