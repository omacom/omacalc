# Omacalc

A dead-simple calculator built with Qt Quick and C++ that automatically follows the Omarchy theme and system dark/light mode.

<img width="800" alt="Omacalc with the Tokyo Night theme" src="screenshots/omacalc.png" />


## Install

Install via the Omarchy Package Repository via the `omacalc` package.

## Usage

The keypad covers the basics: the four arithmetic operators with the usual
precedence (`×` and `÷` before `+` and `−`), decimals, percent, sign toggle,
and backspace. The expression builds up above the display and stays visible
with the result after `=`, so `42 × 3 + 7` reads back exactly as it was entered.
From the keyboard, `^` raises to a power ahead of everything else, so
`2 × 3 ^ 2` gives `18`.

The number display and expression line group whole digits in threes using the system's numeric separators. For example, `1234567.89` reads as `1,234,567.89` in a US locale and `1.234.567,89` in an Italian locale. The decimal key uses the system's decimal separator too.

Percent follows the familiar calculator convention: with a pending `+` or `−`
it takes that percentage of the running total (`200 + 10 % =` gives `220`),
while with `×`, `÷`, or `^` — or on its own — it simply divides by 100.

Everything works from the keyboard too:

- `0-9`, `.`, `+`, `-`, `*` or `x`, `/`, `^`, and `%` enter digits and operators.
  The numpad enters digits whether or not NumLock is on.
- `Enter` or `=` calculates.
- `Backspace` deletes the last digit.
- `C` or `Escape` clears.
- `S` toggles the sign.
- `Ctrl+C` or `Super+C` copies the result, without separators.
- `Ctrl+V` or `Super+V` pastes a number, with or without separators.

## Modes

The tabs along the top switch modes, as do `Ctrl+1` to `Ctrl+7` and
`Ctrl+Tab`. When the window is too narrow for every tab, they fold into one
menu button. The window widens for the plotting modes.

- **Standard** — the keypad calculator described above.
- **Scientific** — type or tap a whole expression and see its value as you
  type: `2sin(30) + √16`, `5!`, `log(8, 2)`, `root(27, 3)`. `DEG`/`RAD`
  switches the angle unit. `Enter` keeps the line in the history and stores
  the value as `ans`. Starting the next line with an operator continues from
  it. `Up` recalls the last line, and clicking a history line edits it again.
  A line like `r = 5` stores a variable, so `π r^2` works on the next line;
  stored variables show as chips that type their name when clicked. The
  history, variables, `ans` and the angle unit are kept between launches.
- **Graphing** — up to six curves `y = f(x)` in different colors. Drag to pan,
  scroll or pinch to zoom around the pointer, and double-click to reset. Hover
  to read each curve's value at the pointer. Asymptotes, as in `tan(x)` or
  `1/x`, are left open instead of joined.
- **Integral** — the definite integral `∫ f(x) dx` from `a` to `b`, computed
  with adaptive Gauss–Kronrod quadrature as you type and shaded on the plot.
  Limits may be expressions (`pi/2`) or `inf`/`-inf` for improper integrals,
  so `e^(-x^2)` from `-inf` to `inf` gives √π ≈ `1.7724538509`.
- **Solver** — the roots of `f(x)`, or of an equation such as `cos x = x`, in
  a range, with its minima and maxima, all marked on the plot. Below them,
  `f(a)`, `f′(a)` and `f″(a)` at a point, with the tangent drawn dashed.
  Clicking a root or turning point takes the derivative there.
- **Units** — one value in every unit of a kind at once: length, mass,
  temperature, area, volume, speed, time, data, energy, power, pressure and
  angle. The value may be an expression. Clicking a row copies its number,
  and `⇄` switches to typing in that unit. Works offline.
- **Programmer** — whole numbers of 8, 16, 32 or 64 bits, signed or
  unsigned, shown in hex, decimal, octal and binary together; click a base
  to type in it. Operators follow C: `& | ^ ~ << >>` (or `and or xor not shl
  shr`), `+ − × ÷ %` and `**`, wrapping at the width as a register does.
  `0x`, `0b` and `0o` prefixes pick a base. Each bit can be clicked to flip
  it, and `Ctrl+C` copies the value in the current base.

Expressions accept `+ − × ÷ ^ !`, parentheses, `|x|`, implicit multiplication
(`2x`, `3(x+1)`, `xsinx`), `π`/`pi`, `e`, and the functions `sin cos tan cot
sec csc asin acos atan sinh cosh tanh asinh acosh atanh sqrt cbrt abs ln log
lg log2 exp floor ceil round sign gamma root mod min max`. `sin^2 x` means
`(sin x)^2`, and `sin 2x` means `sin(2x)`.

Colors follow the current Omarchy theme (`~/.local/state/omarchy/current/theme/colors.toml`)
and re-tint live when the theme changes. Text follows the desktop text size —
`omarchy display text size`, or GNOME's `text-scaling-factor`.

## Requirements

- Qt 6: `qt6-base`, `qt6-declarative`
- `xdg-desktop-portal` and a portal backend

The iA Writer Mono font is bundled under the SIL Open Font License 1.1; see
`fonts/OFL.txt`. The font is copyright Information Architects Inc. and based on
IBM Plex, copyright IBM Corp.

## Development

`bin/build` compiles `build/omacalc` with CMake, and `bin/test` builds and runs the tests offscreen. Building needs `cmake`, `make`, and a C++ compiler on top of the Qt packages above. The package itself is built in [omarchy-pkgs](https://github.com/omacom/omarchy-pkgs/tree/master/pkgbuilds/omacalc).
