# 桌宠项目 (desktop-pet)

## 位置
`D:\desktop-pet\` → 远端 `github.com/potatochild-did/desktop-pet`

## 技术栈
- C++ + SFML 2.6
- GCC 13 编译

## 功能
- 透明窗口桌面宠物
- 动画帧渲染
- HTTP 请求支持
- OpenAL 音频

## 关键文件
| 文件 | 作用 |
|------|------|
| `main.cpp` | 程序入口 |
| `DesktopPetApp.cpp/.h` | 核心应用逻辑 |
| `HttpRequest.cpp/.h` | HTTP 通信 |
| `generate_frames.py` | 动画帧生成脚本 |
| `apikey.txt` | API Key 配置 |

## 编译
```
g++ -std=c++17 main.cpp DesktopPetApp.cpp HttpRequest.cpp -o desktop-pet -lsfml-graphics -lsfml-window -lsfml-system
```
