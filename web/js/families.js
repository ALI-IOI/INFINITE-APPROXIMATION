// families.js - the families of the gallery. Only the equation, the values of the parameter, a view and a note are written
// here; every answer and every picture comes from the C++ engine when the page is open.
// v: [x min, x max, y min, y max].  practice: a good exercise (the engine finds slopes and a closed form).
export const FAMILIES = [
  // lines and conics
  { id: "parabolas", group: "Lines and conics", name: "Parabolas with one vertex", type: "explicit", eq: "y = c x^2", c: "-2, -1, -0.5, -0.25, 0.25, 0.5, 1, 2", n: 8, v: [-4, 4, -3, 3], practice: 1, note: "The usual first example. The answer is a set of ellipses, all of the same shape." },
  { id: "circles", group: "Lines and conics", name: "Circles with one centre", type: "implicit", eq: "x^2 + y^2 = c", c: "1 to 16", n: 6, practice: 1, note: "A radius meets its circle at a right angle, so the answer has to be the lines through the centre." },
  { id: "lines", group: "Lines and conics", name: "Lines through a point", type: "explicit", eq: "y = c x", c: "-3 to 3", n: 7, v: [-4, 4, -3, 3], practice: 1, note: "The circle problem read backwards. Taking the trajectories twice leads back to the start." },
  { id: "hyperbolas", group: "Lines and conics", name: "Rectangular hyperbolas", type: "implicit", eq: "x y = c", c: "-4, -2, -1, 1, 2, 4", n: 6, practice: 1, note: "The answer is the same kind of hyperbola turned by 45 degrees." },
  { id: "hyperbolas-turned", group: "Lines and conics", name: "Hyperbolas on the axes", type: "implicit", eq: "x^2 - y^2 = c", c: "-9, -4, -1, 1, 4, 9", n: 6, practice: 1, note: "The partner of xy = c. Together they are the real and imaginary parts of z²." },
  { id: "ellipses", group: "Lines and conics", name: "Ellipses of one shape", type: "implicit", eq: "x^2 + 2y^2 = c", c: "1, 3, 6, 10, 15", n: 5, practice: 1, note: "The trajectories are the parabolas of the first example." },
  { id: "ellipses-flat", group: "Lines and conics", name: "Flatter ellipses", type: "implicit", eq: "x^2 + 4y^2 = c", c: "1, 4, 9, 16, 25", n: 5, practice: 1, note: "Compare with the ellipses before it: the exponent of x in the answer is the ratio of the two coefficients." },
  { id: "parabolas-side", group: "Lines and conics", name: "Parabolas lying on their side", type: "implicit", eq: "y^2 = 4c x", c: "-2 to 2", n: 8, practice: 1, note: "The same parabolas with x and y exchanged, and the ellipses turn with them." },
  { id: "parabolas-up", group: "Lines and conics", name: "One parabola moved up and down", type: "explicit", eq: "y = x^2 + c", c: "-5 to 3", n: 9, practice: 1, note: "All curves are copies of each other, so the slope depends on x alone." },
  { id: "parabolas-along", group: "Lines and conics", name: "One parabola moved sideways", type: "implicit", eq: "y^2 = x + c", c: "-5 to 5", n: 9, practice: 1, note: "Here the slope depends on y alone." },
  { id: "parallel", group: "Lines and conics", name: "Parallel lines", type: "explicit", eq: "y = 2x + c", c: "-8 to 8", n: 9, practice: 1, note: "The simplest case: constant slope 2, so the answer has constant slope −1/2." },
  { id: "conics-two-points", group: "Lines and conics", name: "Conics through (1, 0) and (−1, 0)", type: "implicit", eq: "x^2 + c y^2 = 1", c: "-3, -1, -0.3, 0.3, 1, 3", n: 6, note: "Positive c gives ellipses, negative c gives hyperbolas. All of them share two points." },
  // circles that share points
  { id: "circles-y-axis", group: "Circles", name: "Circles touching the y-axis at the origin", type: "implicit", eq: "x^2 + y^2 = 2c x", c: "-3, -2, -1, 1, 2, 3", n: 6, practice: 1, note: "A homogeneous equation. The answer is the same picture turned by 90 degrees." },
  { id: "circles-x-axis", group: "Circles", name: "Circles touching the x-axis at the origin", type: "implicit", eq: "x^2 + y^2 = 2c y", c: "-3, -2, -1, 1, 2, 3", n: 6, practice: 1, note: "The partner of the circles that touch the y-axis." },
  { id: "circles-moving", group: "Circles", name: "One circle moved along the x-axis", type: "implicit", eq: "(x-c)^2 + y^2 = 1", c: "-3 to 3", n: 7, v: [-4, 4, -1.5, 1.5], note: "Two circles pass through each point between the lines y = 1 and y = −1, which are the envelope. The trajectories are tractrices." },
  { id: "circles-coaxal", group: "Circles", name: "Circles through two points", type: "implicit", eq: "x^2 + y^2 - 2c y = 1", c: "-3 to 3", n: 7, note: "Every circle passes through (1, 0) and (−1, 0). The trajectories are circles too: this is the bipolar grid." },
  // powers and roots
  { id: "cubics", group: "Powers and roots", name: "Cubics", type: "explicit", eq: "y = c x^3", c: "-2, -1, -0.3, -0.1, 0.1, 0.3, 1, 2", n: 8, v: [-4, 4, -3, 3], practice: 1, note: "For y = cxⁿ the trajectories are always x² + ny² = k." },
  { id: "quartics", group: "Powers and roots", name: "Fourth powers", type: "explicit", eq: "y = c x^4", c: "-1, -0.3, -0.1, -0.02, 0.02, 0.1, 0.3, 1", n: 8, v: [-4, 4, -3, 3], practice: 1, note: "The next step after cubics: the ellipses become flatter still." },
  { id: "semicubical", group: "Powers and roots", name: "Semicubical parabolas", type: "implicit", eq: "y^2 = c x^3", c: "0.05, 0.2, 0.6, 2", n: 4, v: [-1, 7, -3, 3], practice: 1, note: "Each curve has a cusp at the origin, and the ellipses pass round it." },
  { id: "roots", group: "Powers and roots", name: "Square roots", type: "explicit", eq: "y = c sqrt(x)", c: "-3 to 3", n: 7, v: [-1, 7, -3, 3], practice: 1, note: "The curves exist only for positive x. They are halves of the parabolas y² = c²x." },
  { id: "inverse-square", group: "Powers and roots", name: "Inverse squares", type: "explicit", eq: "y = c/x^2", c: "-4, -2, -0.5, 0.5, 2, 4", n: 6, practice: 1, note: "The exponent is −2, so x² − 2y² = k: hyperbolas instead of ellipses." },
  { id: "reciprocal-shift", group: "Powers and roots", name: "Shifted reciprocals", type: "explicit", eq: "y = 1/(x+c)", c: "-4 to 4", n: 7, practice: 1, note: "First solve for c: it is 1/y − x. Then the slope is −y², and the rest is one integral." },
  { id: "lines-over-lines", group: "Powers and roots", name: "Fractions of lines", type: "explicit", eq: "y = x/(1+c x)", c: "-2 to 2", n: 9, practice: 1, note: "The slope becomes y²/x², and the answer is x³ + y³ = k." },
  // exponentials, logarithms
  { id: "exponentials", group: "Exponentials and logarithms", name: "Exponential growth", type: "explicit", eq: "y = c e^x", c: "-2 to 2", n: 9, practice: 1, note: "The slope equals the height, so the trajectories are one parabola moved sideways." },
  { id: "decay", group: "Exponentials and logarithms", name: "Exponential decay", type: "explicit", eq: "y = c e^(-2x)", c: "-2, -1, -0.4, -0.1, 0.1, 0.4, 1, 2", n: 8, practice: 1, note: "The same idea with slope −2y." },
  { id: "bells", group: "Exponentials and logarithms", name: "Bell curves", type: "explicit", eq: "y = c e^(-x^2)", c: "-3 to 3", n: 7, v: [-4, 4, -3, 3], practice: 1, note: "A logarithm appears in the answer because x stands in the denominator." },
  { id: "logs", group: "Exponentials and logarithms", name: "Logarithms", type: "explicit", eq: "y = c ln(x)", c: "-2 to 2", n: 9, v: [-0.5, 7.5, -3, 3], note: "All curves meet at (1, 0). Integrating x ln x needs integration by parts." },
  { id: "log-shift", group: "Exponentials and logarithms", name: "One logarithm moved up and down", type: "explicit", eq: "y = ln(x) + c", c: "-4 to 4", n: 9, v: [-0.5, 7.5, -3, 3], practice: 1, note: "The trajectories are parabolas, although the curves look nothing like them." },
  { id: "linear-equation", group: "Exponentials and logarithms", name: "Solutions of y′ = 1 + x − y", type: "explicit", eq: "y = x + c e^(-x)", c: "-3 to 3", n: 7, note: "The family is itself the solution of a linear equation. The trajectories need the linear method with x and y exchanged." },
  // trigonometric and hyperbolic
  { id: "sines", group: "Waves and hyperbolic curves", name: "Sine waves of every height", type: "explicit", eq: "y = c sin(x)", c: "-3 to 3", n: 7, v: [-6.5, 6.5, -4, 4], practice: 1, note: "All waves meet where sin x = 0. The trajectories cannot cross the lines where cos x = 0." },
  { id: "sines-up", group: "Waves and hyperbolic curves", name: "One sine wave moved up and down", type: "explicit", eq: "y = sin(x) + c", c: "-4 to 4", n: 9, v: [-6.5, 6.5, -4, 4], note: "At the top of a wave the curve is flat, so the trajectory is vertical there." },
  { id: "tangents", group: "Waves and hyperbolic curves", name: "One tangent curve moved up and down", type: "explicit", eq: "y = tan(x) + c", c: "-4 to 4", n: 9, v: [-1.5, 1.5, -1.2, 1.2], practice: 1, note: "The slope is 1 + tan²x, so the answer contains the integral of cos²x." },
  { id: "cosh", group: "Waves and hyperbolic curves", name: "Hyperbolic cosines", type: "explicit", eq: "y = c cosh(x)", c: "-2, -1, -0.5, -0.2, 0.2, 0.5, 1, 2", n: 8, v: [-4, 4, -3, 3], practice: 1, note: "y = cosh x is the shape of a hanging chain; here it is only stretched." },
  { id: "exp-cos", group: "Waves and hyperbolic curves", name: "Real part of eᶻ", type: "implicit", eq: "e^x cos(y) = c", c: "-4, -2, -1, -0.3, 0.3, 1, 2, 4", n: 8, practice: 1, note: "The trajectories are the imaginary part, eˣ sin y = k, written with a logarithm." },
  { id: "sin-sinh", group: "Waves and hyperbolic curves", name: "Real and imaginary parts of cos z", type: "implicit", eq: "sin(x) sinh(y) = c", c: "-3, -1, -0.3, 0.3, 1, 3", n: 6, v: [-4, 4, -3, 3], practice: 1, note: "The answer is cos x cosh y = k. The two families come from one complex function." },
  // cubic and quartic curves
  { id: "cissoids", group: "Classic named curves", name: "Cissoids of Diocles", type: "implicit", eq: "y^2 (2c - x) = x^3", c: "-3, -2, -1, -0.5, 0.5, 1, 2, 3", n: 8, v: [-4, 4, -3, 3], note: "A homogeneous equation in disguise, with a quartic answer." },
  { id: "folium", group: "Classic named curves", name: "Folium of Descartes", type: "implicit", eq: "x^3 + y^3 = 3c x y", c: "-2, -1, 1, 2", n: 4, v: [-4, 4, -3, 3], note: "The program finds no closed form here. The page says which methods it tried and where each one stopped." },
  { id: "lemniscates", group: "Classic named curves", name: "Lemniscates of Bernoulli", type: "polar", eq: "r^2 = c cos(2t)", c: "1, 4, 9, 16", n: 4, v: [-5, 5, -3, 3], note: "The trajectories are lemniscates again, turned by 45 degrees." },
  { id: "cardioids", group: "Classic named curves", name: "Cardioids", type: "polar", eq: "r = c(1 + cos(t))", c: "0.5 to 3", n: 6, v: [-5, 7, -4, 4], practice: 1, note: "The answer is a second set of cardioids that point the other way." },
  { id: "limacons", group: "Classic named curves", name: "Limaçons", type: "polar", eq: "r = c + cos(t)", c: "0.5 to 4", n: 7, note: "c moves the curve outward without changing the cosine, so the answer mixes 1/r with a logarithm." },
  { id: "roses", group: "Classic named curves", name: "Roses with three petals", type: "polar", eq: "r = c sin(3t)", c: "1, 2, 3, 4", n: 4, practice: 1, note: "Each trajectory runs between two petals." },
  { id: "strophoid", group: "Classic named curves", name: "Curves with a loop", type: "implicit", eq: "y^2 = x^2 (1 - c x)", c: "-1, -0.5, -0.25, 0.25, 0.5, 1", n: 6, v: [-5, 5, -3, 3], note: "All loops cross themselves at the origin." },
  // polar
  { id: "polar-circles", group: "Polar equations", name: "Circles through the origin, in polar form", type: "polar", eq: "r = c sin(t)", c: "-4, -3, -2, -1, 1, 2, 3, 4", n: 8, practice: 1, note: "In polar form the whole problem is one line. Compare it with the circles that touch the x-axis." },
  { id: "log-spirals", group: "Polar equations", name: "Logarithmic spirals", type: "polar", eq: "r = c e^(t/4)", c: "0.5, 1, 1.5, 2", n: 4, trange: "-6 to 6", v: [-5, 5, -4, 4], note: "The slope angle is the same everywhere, so the trajectories are spirals that wind the other way." },
  { id: "archimedes", group: "Polar equations", name: "Spirals of Archimedes", type: "polar", eq: "r = c t", c: "0.3, 0.5, 0.8", n: 3, trange: "0 to 12", note: "The distance from the centre grows in step with the angle." },
  { id: "polar-parabolas", group: "Polar equations", name: "Parabolas with one focus", type: "polar", eq: "r = c/(1 + cos(t))", c: "0.5, 1, 2, 3, 4", n: 5, practice: 1, note: "The trajectories are the same kind of parabola, opening the other way." },
  // parametric and self-orthogonal
  { id: "confocal-parabolas", group: "Self-orthogonal families", name: "Confocal parabolas", type: "implicit", eq: "y^2 = 4c(x + c)", c: "-3, -2, -1, -0.4, 0.4, 1, 2, 3", n: 8, note: "Two parabolas pass through each point, and they cross at a right angle: the family is its own answer." },
  { id: "confocal-conics", group: "Self-orthogonal families", name: "Confocal ellipses and hyperbolas", type: "implicit", eq: "x^2/c + y^2/(c-4) = 1", c: "0.5, 1.5, 3, 5, 7, 10, 14", n: 7, note: "For c above 4 the curves are ellipses, below 4 hyperbolas, all with the same foci." },
  { id: "moving-circles", group: "Parametric equations", name: "The moving circle, in parametric form", type: "parametric", eq: "x = c + cos(t), y = sin(t)", c: "-3 to 3", n: 7, v: [-4, 4, -1.5, 1.5], note: "With t as a variable the equation for the trajectories becomes separable." },
  { id: "elliptic-net", group: "Parametric equations", name: "Elliptic coordinates", type: "parametric", eq: "x = cosh(c) cos(t), y = sinh(c) sin(t)", c: "0.2 to 1.8", n: 7, v: [-4, 4, -3, 3], note: "The trajectories are the curves with constant t: hyperbolas with the same foci." },
  { id: "moving-parabola", group: "Parametric equations", name: "Stretched parabolas, in parametric form", type: "parametric", eq: "x = c t, y = c t^2", c: "-3, -2, -1, 1, 2, 3", n: 6, trange: "-4 to 4", note: "These are the curves y = x²/c with another starting description." },
];

// The inputs of one family, as the form of the main page and the engine want them.
export function inputsOf(f, traj = 12) {
  const v = f.v || [-5, 5, -4, 4];
  return { type: f.type, eq: f.eq, param: f.param || "c", c: f.c, n: String(f.n), xmin: String(v[0]), xmax: String(v[1]), ymin: String(v[2]), ymax: String(v[3]),
    traj: String(traj), angle: "90", trange: f.trange || "", solver: "" };
}
export const byId = (id) => FAMILIES.find((f) => f.id === id);
