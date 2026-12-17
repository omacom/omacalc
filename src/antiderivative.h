#pragma once

#include <QString>

// Finds F(x) with F′(x) = f(x) in closed form, for the functions a first
// calculus course integrates: polynomials, powers, exponentials, logarithms,
// trigonometric and hyperbolic functions and their inverses of a linear
// argument, rational functions over a linear or quadratic denominator,
// integration by parts and the substitutions where f′(g(x))·g′(x) shows.
//
// The answer is text the calculator parses back, such as "x^3/3 - cos(x)",
// so it can be drawn as a curve. Every answer is checked by differentiating
// it numerically against f before it is returned; an empty string means no
// rule fitted, not that no antiderivative exists.
QString antiderivative(const QString &function);
