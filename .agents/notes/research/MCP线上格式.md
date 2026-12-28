# MCP 线上格式

从 DSH 自带的 `@modelcontextprotocol/{core,client,server}` 2.2.0 源码读出来的、写固件服务端时真正要对的字节。

源码位置：`/var/home/linuxbrew/.linuxbrew/lib/node_modules/@deepseek-ai/dsh/node_modules/@modelcontextprotocol/`，客户端源文件可从 `client/dist/src-xKF0PJN-.mjs.map` 的 `sourcesContent` 还原。

## 分帧

- stdio 是换行分隔的 JSON，一条消息一行；发送端 `JSON.stringify(message) + "\n"`（`client/dist/src-xKF0PJN-.mjs:6761`）。
- 读端按 `\n` 切，去掉行尾 `\r`；解析出 `SyntaxError` 的行直接跳过，schema 不过则报错（`client/dist/stdio.mjs` 的 `ReadBuffer`）。
- 服务端 stdout 只能有这些 JSON 行，任何日志都会污染协议。

## 版本协商

- 客户端默认 `mode: 'legacy'`（只走 2025 的 `initialize`）；`mode: 'auto'` 才先探测 `server/discover`。DSH 的 MCP client 用 `auto`（`dsh-mcp-client/src/connection.ts:386`、`probe.ts:69`）。
- modern 修订只有 `2026-07-28` 一个（`protocolEras.ts:25-33`）。
- 探测在 stdio 上由同参数的临时子进程发出，probe 请求就是 `server/discover`，params 带完整 `_meta`（`versionNegotiation.ts:356-376`）。
- 判定 modern：`result` 通过 DiscoverResult 校验，且 `supportedVersions` 含 `2026-07-28`（`probeClassifier.ts` `classifyResult`）；否则退回 legacy `initialize`。
- 结论：只实现 `server/discover` 的固件，DSH 能直接连上；对 `initialize` 回 `-32601` 不影响。

## 请求信封

每个请求的 `params._meta` 带三个保留键（`core/dist/auth-BNDyLTqp.mjs`）：

- `io.modelcontextprotocol/protocolVersion`
- `io.modelcontextprotocol/clientInfo`
- `io.modelcontextprotocol/clientCapabilities`

响应 result 的 `_meta` 可带 `io.modelcontextprotocol/serverInfo`（`{name, version}`），建议每次都带。

## 结果形状

2026 修订里，服务端**必须**在 result 里写 `"resultType":"complete"`；缺了客户端报 `Invalid result for <method>: missing required resultType`（`client/dist/src-xKF0PJN-.mjs`）。

`server/discover`：

```json
{"supportedVersions":["2026-07-28"],"capabilities":{"tools":{}},"instructions":"...","ttlMs":0,"cacheScope":"private","resultType":"complete"}
```

`tools/list`：`ttlMs`、`cacheScope` 必填；`tools[]` 每项 `name` 必填、`inputSchema` 必须含 `"type":"object"`。

`tools/call`：`content` 数组必填；`isError`、`structuredContent` 可选。DSH 把 `content` 里的 text 给模型（`dsh-mcp-client/src/tools.ts:468`），`structuredContent` 只用于 outputSchema 校验；工具结果要模型看得见，就把 JSON 文本放进 `content[0].text`。

## 其他

- 其他 method 回 `-32601` 即可；没有 `id` 的通知不用回。
- 请求 `id` 可以是数字或字符串，原样回显；客户端按 `Number(id)` 匹配。
