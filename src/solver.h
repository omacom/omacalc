#pragma once

#include <QString>
#include <functional>
#include <vector>

// Numerical tools for one function of x: where it is zero, where it turns,
// and how steep it is at a point. They take any callable so the tests can
// feed plain lambdas and the interface can feed a compiled Expression.
using RealFunction = std::function<double(double)>;

struct Extremum {
    double x = 0;
    double y = 0;
    bool maximum = false;
};

struct FunctionAnalysis {
    std::vector<double> roots;
    std::vector<Extremum> extrema;
    // True when there were more than the cap, as for sin(1/x) near zero.
    bool truncated = false;
};

// Scans [from, to] for sign changes and turning points, refining each with
// Brent's method or a golden-section search. A sign change across an
// asymptote, as tan(x) has at π/2, is not a root and is left out. A root
// where the curve only touches zero, as x² does, is found from the turning
// point that sits on the axis.
FunctionAnalysis analyzeFunction(const RealFunction &f, double from, double to,
                                 int samples = 4000, int maxPoints = 50);

// The first and second derivative by central differences, extrapolated to
// zero step (Ridders' method), which keeps about ten correct digits instead
// of the five a single difference gives. NaN where it does not exist.
double firstDerivative(const RealFunction &f, double x, double *errorEstimate = nullptr);
double secondDerivative(const RealFunction &f, double x, double *errorEstimate = nullptr);

// "x^2 = 2" becomes "(x^2) - (2)", so an equation can be solved for its
// roots. A leading "y =" or "f(x) =" is just a name and is dropped.
QString equationAsFunction(const QString &text);
