# 《丑小鸭》构建入口。所有产物写入 build/，不改动源码和素材。
CXX := clang++
CXXFLAGS := -std=c++20 -O2 -w -Ithird_party/metal-cpp
LDFLAGS := -framework Metal -framework Foundation -framework QuartzCore
HEADERS := $(wildcard src/*.hpp) src/shared.h
PY := uv run -q

# 单帧预览参数：镜头编号、镜头内秒数、画面尺寸
SHOT ?= s01
T ?= 9
W ?= 1920
H ?= 1080

.PHONY: all still timeline audio shots film covers clean

all: build/film build/cover

build/film: src/film.cpp $(HEADERS)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

build/cover: src/cover.cpp src/film.cpp $(HEADERS)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# 渲染一帧：make still SHOT=s30 T=7.5
still: build/film
	@mkdir -p build/stills
	build/film src $(SHOT) $(W) $(H) still build/stills/$(SHOT) $(T)

# 由录音、旁白稿和镜头时长推出句表与时间线
timeline:
	$(PY) tools/align_voice.py
	$(PY) tools/make_timeline.py

# 配乐、音效、终混，最后核对旁白首尾是否完整
audio: build/audio/mix.wav

build/audio/mix.wav: assets/timeline.json $(wildcard assets/voice/*.wav) tools/compose_music.py tools/make_sfx.py tools/mix.py
	$(PY) tools/compose_music.py
	$(PY) tools/make_sfx.py
	$(PY) tools/mix.py
	$(PY) tools/check_voice.py

# 逐镜渲染 4K，已完成的镜头自动跳过
shots: build/film
	$(PY) tools/render_shots.py build/film build/shots 3840 2160

# 字幕图、分段编码、合入终混
film: audio shots
	$(PY) tools/make_subtitles.py build/subtitles 3840 2160
	$(PY) tools/assemble.py build/shots build/subtitles build/segments 3840 2160 build/ugly-duckling-4k.mp4

covers: build/cover
	$(PY) tools/make_covers.py build/cover build/cover-work build/covers

clean:
	rm -rf build
