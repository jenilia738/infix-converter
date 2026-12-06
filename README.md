 # Infix to Postfix Converter (C) + 3D Visualizer

A menu-driven C program that validates infix expressions, converts them to postfix and prefix, evaluates them, and builds expression trees—paired with an interactive browser-based 3D visualizer.

**🔗 Live demo:** https://jenilia738.github.io/infix-converter/

## Features

- **Validation:** Checks bracket balance, type matching, and operator syntax with a `^` error pointer
- **Conversion:** Supports multi-character operands, brackets `() {} []`, binary operators `+ - * / % ^`, and unary `+` / `-` (`~`)
- **Step-by-Step Output:** Displays live conversion and evaluation stack tables plus expression tree traversals
- **3D Visualizer:** Self-contained Three.js web app (`docs/index.html`) to animate and inspect every step

## Quick Start

```bash
gcc src/infix_converter.c -o infix_converter -lm
./infix_converter

