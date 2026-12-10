# ALAS 自动重复作战 — 设计与进度记录

## 目标
在 mageHEART/Azurlane-Build（JMBQ MOD 构建）中加入"ALAS 自动重复作战"：
在战斗结算界面自动点击"再次出击/确认"实现循环作战。

## 关键结论（已验证）
1. 游戏战斗逻辑 100% 在 Lua（toLua + 热更新），C# 层只有 toLua Wrap 类。
2. Lua 包 scripts64/scripts32 是加密容器（非标准 UnityFS 头），改 Lua 成本高 → 放弃。
3. 走 Unity 官方 API（未加密）：枚举 UnityEngine.UI.Button → 匹配子 Text 文本 → onClick.Invoke()。
4. JMBQ 菜单内容来自 native getData2()（在混淆 libJMBQ.so 内），无法低成本低风险地加菜单项。
5. JMBQ manifest 已申请 SYSTEM_ALERT_WINDOW → 可自绘悬浮开关。
6. 目标环境：B服 com.bilibili.azurlane，模拟器 x86_64；so 需 arm64-v8a + x86_64。
7. 已 dump 游戏完整 il2cpp（分析机 ~/Il2CppDumper/dump.cs，44MB，11780 类）。

## 架构
- libalas.so（alas_mod/native/alas.cpp）
  - dlopen("libil2cpp.so") 解析 il2cpp_* 导出符号（无需 Dobby hook）
  - 工作线程：轮询 FindObjectsOfType(Button) → enabled/interactable/activeInHierarchy 过滤
    → 子 Text 文本匹配配置列表 → onClick.Invoke()（每次扫描最多点一个）
  - 配置热加载：/sdcard/Android/data/com.bilibili.azurlane/files/alas_config.txt
    （enabled / interval / texts，用 | 分隔）
  - 入口：Java_com_alas_Boot_nativeStart / alas_start（C 入口兜底）
- com/alas/Boot.smali：System.loadLibrary("alas") + nativeStart，异常全吞不崩游戏
- 注入：merge_build.sh 新增 INJECT_ALAS()（拷 so 到 lib/<abi>、拷 smali、
  在 UnityPlayerActivity.<init> 的 Main;->Start()V 后插 Boot;->Init()V）
- CI：两个 workflow 加 NDK r27c + cmake ninja 编译步骤

## 已完成
- [x] il2cpp dump 与 hook 点分析
- [x] alas.cpp / CMakeLists.txt / Boot.smali / INJECT_ALAS.sh / config 模板
- [x] 修改版 merge_build.sh（out_merge_build.sh）、main.yml、xapk.yml（out_*.yml）
- [x] fork 提交完成（QiwKKT token 有 Contents:Write；workflows 文件除外）
- [x] 首次 CI 构建成功（run 48494324314）→ Release 3.4.0-APK：Bilibili-V.9.8.3.7z.001/002
- [x] ptrace 注入实验：libalas 在真实游戏进程加载成功，"ALAS lib loaded, il2cpp resolved"
- [x] v2 悬浮开关：Overlay.smali + Overlay$Click.smali（TYPE_APPLICATION_OVERLAY，
      无权限时静默失败退化到配置文件开关）
- [x] 修复严重 bug：构造函数只解析符号未启动线程 → alas_on_load 末尾直接 alas_start()
- [x] alas.cpp 增强：debug 配置（打印可见按钮文本）、TMP 兜底、就绪日志

## 待办
- [ ] 真机验证：用户安装 Release APK → 结算界面实测 → logcat -s ALAS 调参
- [ ] workflow yml 手动粘贴（token 无 Workflows 权限，403；out_main.yml/out_xapk.yml 已备好）
- [ ] v2 保护逻辑：油量不足/弹窗风暴防护（限制连续点击次数/频率）

## 注入实验教训（x86_64 模拟器 ptrace）
- bionic libc 有多个加载基址，必须选带 r-xp 的那份；syscall 指令运行时地址 =
  r-xp 段映射起点 + (vaddr − 0x47000)，libc vaddr 0x5dc36 处
- int3 不能打在共享热点代码（epoll_wait）上，其他线程踩中直接崩；返回点应放
  私有 RWX 暂存页（remote mmap prot=7，PTRACE_SINGLESTEP 过 syscall 指令）
- app 进程（targetSdk 29+）dlopen /data/data/<pkg>/files 下的 so 在部分设备上
  静默失败 → APK 正规加载（nativeLibraryDir）无此问题

## 恢复上下文要点
- 分析机：~/inbox 有 libil2cpp.so + global-metadata.dat；~/Il2CppDumper 是 dump 环境
- 手机：B服游戏包名 com.bilibili.azurlane；dump 副本在 /sdcard/KPM-MemScanner/alas_dump/
- 本地工作区 alas_mod/ 下所有 alas_mod/native、smali、patch、config、out_*.yml 即待提交内容
- GitHub token：当前 token 无 Contents:Write，提交被 403
