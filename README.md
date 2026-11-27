# AlphaMeow（阿法喵呜）

**[打开棋盘，与 AlphaMeow 对弈](https://wenxin666-code.github.io/AlphaMeow/)**

AlphaMeow 是一个可在浏览器运行的 15×15 自由五子棋对手。玩家可以选择执黑或执白，也可以重新开局。AlphaMeow 执黑时从正中心 H8 开局，其余落子沿用提交过的 Version 2 权重和 11 层棋形搜索配置。模型和搜索引擎在浏览器的后台线程运行，落子无需调用远程服务。

## 模型

- 策略网络由 32 个卷积通道和 5 个残差块组成，共 93,121 个参数。输入始终以当前行棋方为视角，两个通道分别表示己方和对方棋子。
- C++ 搜索按网络先验与棋形排序候选点，最多完成 11 层常规搜索，常规节点上限 130,000。单独的棋形验证预算为 140。
- 课堂项目的 96 个新开局换色复测中，11 层配置对 9 层配置取得 115 胜、77 负。该结果来自本地对局。
- 浏览器权重为小端 float32。张量顺序、来源哈希和精确搜索配置见 [模型清单](model/manifest.json)。仓库包含推理所需的权重。课程棋谱、固定对手权重及作业附件留在原项目。

## 目录

```text
docs/                静态对弈页面及发布资产
  assets/            WebAssembly 引擎和模型权重
engine/              C++ 策略网络推理与棋形搜索
model/               权重来源、张量顺序与搜索配置
tools/               导出、构建和验证脚本
licenses/            随 WebAssembly 引擎分发的第三方许可
```

## 本地运行

在项目根目录执行，然后打开 `http://localhost:8765/`。使用支持 WebAssembly SIMD 的现代浏览器。

```sh
python -m http.server 8765 --directory docs
```

方向键可移动棋盘焦点，回车或空格落子。黑棋先行，横、竖或斜线连续五颗及以上获胜。棋盘填满且无人获胜时为平局。

## 构建与维护

网页布局和样式在 `docs/index.html` 和 `docs/style.css`。棋局交互在 `docs/app.js`，规则判定在 `docs/rules.js`，引擎调用在 `docs/engine-worker.js`。只调整网页外观时可直接编辑静态文件。

在 Linux 或 WSL 中用 [WASI SDK 27](https://github.com/WebAssembly/wasi-sdk/releases/tag/wasi-sdk-27) 重建引擎。提交更新后的引擎或权重时，运行冒烟测试并更新 `docs/index.html` 中 `app.js` 的版本参数，以便浏览器加载新版资源。GitHub Pages 从 `main` 的 `/docs` 发布。

```sh
WASI_SDK_PATH=/path/to/wasi-sdk-27 bash tools/build-wasm.sh
node tools/smoke-test.mjs
```

使用 PyTorch 和 NumPy 可从原始训练检查点重新导出同一组权重。

```sh
python tools/export_weights.py /path/to/student.pt
```

## 第三方组件

浏览器引擎通过 WASI SDK 27 构建，静态链接了 LLVM 运行时、C++ 标准库和 WASI libc。相应许可见 [`licenses/`](licenses/)。
