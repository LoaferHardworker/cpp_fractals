# Fractals Lab

Графическое приложение на C++/OpenGL для визуализации фракталов (бассейны Ньютона, множества Жюлиа и Мандельброта) с вычислениями на GPU. Собирается под Windows и Linux из одних и тех же исходников.

## Возможности

- Бассейны Ньютона для произвольных функций, задаваемых формулой (`z^3-1`, `cos(z)`, `sin(z)-z/2`, ...)
- Множества Жюлиа и Мандельброта
- Панорамирование (ЛКМ) и зум к точке под курсором (колесо)
- Несколько режимов раскраски (по корням, по фазе, психоделическая)
- Интерактивные параметры — любое неизвестное имя в формуле становится слайдером
- Экспорт PNG в произвольном разрешении с суперсэмплингом
- Адаптивное качество: быстрый рендер во время взаимодействия, доводка в покое

---

## Системные требования

| | Минимум | Рекомендуется |
|---|---|---|
| **GPU** | OpenGL 3.3 Core (Intel HD 4000 и новее) | Дискретная NVIDIA/AMD |
| **CPU** | Любое современное | Многоядерный для CMake-параллельной сборки |
| **RAM** | 4 ГБ | 8 ГБ (экспорт 4K) |
| **Диск** | ~500 МБ (в основном GLFW + ImGui) | |

---

## Linux

### Предварительные зависимости

**Debian/Ubuntu (22.04+):**

```bash
sudo apt update
sudo apt install -y \
    build-essential cmake git \
    xorg-dev libgl1-mesa-dev \
    libwayland-dev libxkbcommon-dev wayland-protocols
```

`wayland-*` нужны для сборки GLFW с поддержкой Wayland. Если их нет в вашем дистрибутиве или они конфликтуют — см. [проблемы](#если-glfw-не-собирается).

**Fedora/RHEL:**

```bash
sudo dnf install -y \
    gcc gcc-c++ cmake make git \
    mesa-libGL-devel libXcursor-devel libXi-devel libXinerama-devel libXrandr-devel \
    wayland-devel libxkbcommon-devel wayland-protocols-devel
```

**Arch:**

```bash
sudo pacman -S base-devel cmake git mesa xorg-server-devel \
               wayland libxkbcommon wayland-protocols
```

### Сборка

```bash
git clone https://github.com/LoaferHardworker/cpp_fractals.git
cd cpp_fractals

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

GLFW и ImGui скачаются автоматически через FetchContent при первом `cmake -S ... -B build` — это занимает 30–60 секунд.

### Запуск

```bash
cd build
./cpp_fractals
```

---

## Windows

### Предварительные зависимости

1. **Visual Studio 2022** ([бесплатная версия Community](https://visualstudio.microsoft.com/vs/community/)).
   При установке обязательно выбери workload **«Разработка классических приложений на C++»** (Desktop development with C++). Вместе с ним установятся MSVC, CMake и Git.

2. Проверь, что в `PATH` есть `cmake` и `git`:
   ```powershell
   cmake --version
   git --version
   ```
   Если нет — добавь их вручную или открой **Developer PowerShell for VS 2022** (из меню Пуск), там всё уже настроено.

### Сборка из командной строки

```powershell
git clone https://github.com/LoaferHardworker/cpp_fractals.git
cd cpp_fractals

cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release -j
```

Исполняемый файл появится в `build/Release/cpp_fractals.exe`. GLFW и ImGui скачаются автоматически.

### Запуск

```powershell
cd build\Release
.\cpp_fractals.exe
```

### Сборка и запуск из Visual Studio

Можно открыть проект в VS: **File → Open → CMake...** и выбрать `CMakeLists.txt` из корня репозитория.

- В Solution Explorer выбери `cpp_fractals.exe` как Startup Project.
- CMake-пресет по умолчанию уже настроит рабочую директорию (`$<TARGET_FILE_DIR:cpp_fractals>`) — это прописано в `CMakeLists.txt` через `VS_DEBUGGER_WORKING_DIRECTORY`, так что запуск по F5 работает из коробки, и шейдеры находятся.
- Сборка: `Build → Build Solution` (Ctrl+Shift+B). Запуск: F5.

---

## Управление

| Действие | Управление |
|---|---|
| Панорамирование | Левая кнопка мыши + движение |
| Зум к точке под курсором | Колесо мыши |
| Зум от центра | `+` / `-` (или `Numpad +/-`) |
| Панорамирование клавиатурой | Стрелки |
| Смена формулы (при выборе NewtonExpr) | Ввод текста в поле + Enter |
| Смена фрактала | Комбо-бокс в панели |
| Сброс вида | Кнопка **Reset view** |
| Экспорт PNG | Заполнив поля в секции Export, нажать **Export PNG** |
| Выход | Закрыть окно |

---

## Структура проекта

```
cpp_fractals/
├── CMakeLists.txt                 # корневой CMake
├── shaders/                       # GLSL-исходники (копируются к exe)
│   ├── fullscreen.vert
│   ├── newton.frag                # шаблон бассейна Ньютона
│   ├── escape.frag                # шаблон Жюлиа/Мандельброт
│   ├── common/
│   │   ├── complex.glsl           # комплексная арифметика
│   │   └── dual.glsl              # автоматическое дифференцирование
│   └── bodies/                    # конкретные формулы
│       ├── z3minus1.glsl
│       ├── cos.glsl
│       ├── julia.glsl
│       └── mandelbrot.glsl
├── src/
│   ├── app/                       # main, ввод, качество
│   ├── core/                      # модель данных, выражения, view
│   │   └── expr/Expr.cpp          # лексер+парсер+codegen
│   ├── render/                    # GL-обвязка, рендерер, тайлы
│   ├── ui/                        # ImGui-слой и панели
│   └── export/                    # PNG, суперсэмплинг
└── third_party/
    ├── glad/                      # загрузчик GL (vendored)
    └── stb/stb_image_write.h      # запись PNG (vendored)
```

---

## Проблемы и их решения

### `glad: не удалось загрузить GL`

Значит, драйвер вашей видеокарты не поддерживает GL 3.3 Core. На Linux убедитесь, что работаете под полноценной Xorg/Wayland с драйвером GPU (проверьте: `glxinfo | grep "OpenGL version"` — должно быть ≥ 3.3). На Windows обновите драйвер с сайта производителя.

### `FBO incomplete: 0x8CD5`

`0x8CD5` = `GL_FRAMEBUFFER_UNSUPPORTED`. Редкий случай на очень старых GPU. Попробуйте запустить на другой машине.

### Если GLFW не собирается

На некоторых минимальных контейнерах отсутствуют зависимости для Wayland. Отключите Wayland-сборку:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DGLFW_BUILD_WAYLAND=OFF
```

### `[glfw 65544] Wayland: The window manager does not support XDG decoration`

Косметическое предупреждение, не мешает работе. Если хочется его убрать:

```bash
XDG_CURRENT_DESKTOP=sway ./cpp_fractals
```
(замените `sway` на имя вашего DE/WM).

### При запуске чёрный экран / `no shaders found`

Вы запускаете из другой директории, где нет `shaders/`. Либо перейдите `cd build && ./cpp_fractals`, либо укажите путь: `./cpp_fractals /полный/путь/к/shaders`.

### Смена coloring не меняет картинку

Проверьте `Renderer.cpp` — внутри `Renderer::draw` должна быть строка `sh.set1i("u_colorMode", u.colorMode);`. Если её нет, добавьте.

### `GPU timer недоступен, авто-качество отключено`

Ваш GPU-драйвер не возвращает `GL_TIME_ELAPSED` (часто бывает на виртуальных машинах и некоторых мобильных чипах). Авто-адаптация качества работать не будет, но фиксированные 1x/2x и экспорт — да.

### `shader compilation failed (see console)`

Смотрите stderr — там лог от GL с точным указанием строки и типа ошибки. Частая причина — синтаксическая ошибка в вашей формуле (в этом случае приложение не упадёт, а оставит старую картинку и покажет ошибку в панели).

### На Windows при компиляции `imgui_impl_opengl3.cpp` конфликт макросов `glXxx`

Убедитесь, что `imgui_impl_opengl3.cpp` и файлы, включающие `<glad/gl.h>`, не оказываются в одном .cpp. `ImGuiLayer.cpp` и `Panels.cpp` не должны `#include <glad/gl.h>`.

---

## Добавление новых формул

### Бассейн Ньютона

Создайте файл `shaders/bodies/myformula.glsl`:

```glsl
// f(z) = z^4 + a*z - 1
#define FAR_DEGREE 4
#define FAR_RADIUS 1e3

vec4 f_df(vec2 z) {
    vec2 z2 = csqr(z);
    vec2 z4 = csqr(z2);
    return vec4(
        z4 + u_p[0]*z - vec2(1.0, 0.0),   // f(z)
        4.0*cmul(z2, z) + vec2(u_p[0], 0)  // f'(z)
    );
}
```

Запустите приложение — `myformula` появится в комбо-боксе. Перезапуск не нужен, если вы уже в приложении и жмёте **R** для перезагрузки шейдеров.

Альтернативно, выберите в списке **NewtonExpr** и введите формулу в поле `f(z)` — например, `z^4 + a*z - 1`. Буква `a` автоматически станет слайдером.

### Множество Жюлиа

Шаблон `escape.frag` требует три функции: `initZ`, `seedC`, `stepFn`. Создайте `shaders/bodies/myjulia.glsl`:

```glsl
// @param c -0.8 0.156 -2 2 complex
vec2 initZ(vec2 p){ return p; }
vec2 seedC(vec2 p){ return vec2(u_p[0], u_p[1]); }
vec2 stepFn(vec2 z, vec2 c){ return csqr(z) + c; }
```

---

## Лицензия

Свободное использование в образовательных и личных целях. GLFW, ImGui, stb — с соответствующими лицензиями (MIT/zlib/public domain), см. их репозитории.