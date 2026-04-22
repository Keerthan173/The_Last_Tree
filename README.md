# The Last Tree — OpenGL Visual Story

## 📌 Overview

**The Last Tree** is a 5-minute animated visual story built using OpenGL.
It presents an environmental message showing the transition from a healthy ecosystem to destruction and finally to restoration.

---

## Scenes Breakdown

1. **A Living World (0:00–1:00)**
   Lush green forest, birds flying, flowing river.

2. **Destruction Begins (1:00–2:00)**
   Machines enter, trees start falling.

3. **Collapse (2:00–3:00)**
   Buildings replace nature, environment degrades.

4. **The Last Tree (3:00–4:00)**
   One glowing tree remains — symbol of hope.

5. **Hope & Restoration (4:00–5:00)**
   Nature regrows, sky clears, life returns.

---

## 🛠️ Technologies Used

* OpenGL
* GLUT (Graphics Library Utility Toolkit)
* C Programming Language

---

## ⚙️ How to Compile & Run

### Linux

```bash
gcc the_last_tree.c -o the_last_tree -lGL -lGLU -lglut -lm
./the_last_tree
```

### macOS

```bash
gcc the_last_tree.c -o the_last_tree -framework OpenGL -framework GLUT -lm
./the_last_tree
```

### Windows (MinGW)

```bash
gcc the_last_tree.c -o the_last_tree -lopengl32 -lglu32 -lfreeglut -lm
the_last_tree.exe
```

---

## Controls

| Key   | Action                    |
| ----- | ------------------------- |
| SPACE | Pause / Resume            |
| R     | Restart animation         |
| 1–5   | Jump to specific scene    |
| + / - | Increase / Decrease speed |
| F     | Toggle fullscreen         |
| ESC   | Exit                      |

---

## Purpose

This project highlights:

* Environmental destruction caused by humans
* Importance of sustainability
* Hope through restoration and awareness

---

## Output

A real-time animated storytelling experience using OpenGL graphics.

---

## 📌 Future Improvements

* Add sound effects & background music
* Improve textures and lighting
* Add user interaction choices
* Export as video

---


## 📷 Screenshots

### 🌿 Living Forest
![Forest](screenshots/scene1.png)

### 🏭 Destruction Begins
![Destruction](screenshots/scene2.png)

### 🌳 The Collapse
![Collapse](screenshots/scene3.png)

### 🌳 The Last Tree
![Last Tree](screenshots/scene4.png)

### 🌱 Restoration
![Restoration](screenshots/scene5.png)
