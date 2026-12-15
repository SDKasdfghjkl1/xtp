# xtp

## 预计使用的库
1. FTXui -- 主要使用的tui库，用来写界面
2. miniaudio -- 简易的音频播放和处理库，用于处理音频
3. cava -- 用来做音频可视化
4. taglib -- 用来处理获取音频的元数据（歌词，歌手之类的）
5. sqlite_modern_cpp -- 处理SQLite（存歌单）
6. nlohmann_json -- 写配置文件
7. platformdirs -- 获取不同平台的配置文件位置

## 设计
1. 模块化
2. UI设计优先

## plan
1. 把main.cpp里的所有页面相关的定义重构写到/views目录
2. 重构audio/里的播放逻辑(重点)
3. 歌单功能
4. 来一个ai锐评你的歌单
5. 能搞的话重写音频可视化的渲染
