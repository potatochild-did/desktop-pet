# LLM Keypool 项目

## 位置
`D:\llm-keypool\`

## 功能
多账号免费 LLM API key 池化管理，OpenAI 兼容代理。

## 已配置 Provider
| Provider | 免费额度 | 模型 |
|----------|----------|------|
| Google | 1500次/天 | gemini-2.0/2.5-flash |
| Groq | 1000次/天 | llama-3.3-70b, qwen3-32b |
| OpenRouter | 50次/天 | 多种免费模型 |
| Cerebras | 100万token/天 | llama3.3-70b |
| Mistral | 1亿token/月 | mistral-large, codestral |

## Cloudflare Worker
- URL: `https://gemini-proxy.3211667256.workers.dev/v1`
- 用途：国内直连 Gemini API

## 启动命令
```
llm-keypool proxy --port 8000 --capabilities general_purpose,fast,agentic,code
```

## 已知问题
- Windows GBK 编码导致 emoji 显示异常，用 `PYTHONIOENCODING=utf-8` 解决
