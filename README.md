# WINDOWS助手：百度翻译代码替换包

本包包含按当前源码版本修改的三个完整文件：

- `src/translator.h`
- `src/translator.cpp`
- `src/text_services.cpp`

使用方法：备份项目原文件后，将本包中的三个文件覆盖到项目对应的 `src` 目录。

说明：
- 百度翻译通用文本翻译 API：`https://fanyi-api.baidu.com/api/trans/vip/translate`
- 简体中文请求语言代码：`zh`
- 本地 SQLite 历史的目标语言标识继续保留 `zh-Hans`，避免改变既有历史数据。
- APP ID 和密钥继续通过 Windows DPAPI 加密保存到原配置文件路径。
- 旧版 Microsoft Translator 加密配置不会被误识别为百度配置；首次使用需重新填写百度 APP ID 和密钥。
- 项目原 `build_manual.bat` 已链接 `advapi32.lib`、`crypt32.lib`、`winhttp.lib`，无需额外添加链接库。

本代码完成了静态结构检查；当前环境没有 Windows SDK/MSVC，未在此处执行 Windows 编译。
