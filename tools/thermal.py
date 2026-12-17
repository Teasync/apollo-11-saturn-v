#!/usr/bin/env python3
"""Fit the visible source term for a grey emitter to the renderer's solar units.

Run with the CIE 1931 standard observer file as the only argument.
https://cie.co.at/datatable/cie-1931-colour-matching-functions-2-degree-observer
https://files.cie.co.at/Publications-datasets/CIE_xyz_1931_2deg.csv
CIE 018:2019, table 6. The fit is stored in medium.frag.glsl.
"""
import sys
import numpy as np

rows = np.loadtxt(sys.argv[1], delimiter=",")
assert np.array_equal(rows[:, 0], np.arange(360, 831))
T = np.arange(850., 2751.)
w = rows[None, :, 0] * 1e-9
# Planck spectral radiance, W / (m² sr nm)
L = 1.191042972e-16 / (w**5 * np.expm1(1.438776877e-2 / (w*T[:,None]))) * 1e-9
# Project onto the standard observer, then into linear sRGB. A white
# Lambertian normal to the extraterrestrial sun reflects 6.15/pi.
M = np.array([[3.24045, -1.53714, -.49853],
              [-.969266, 1.8760108, .041556],
              [.055643, -.204026, 1.057225]])
rgb = ((L @ rows[:, 1:]) * (683. / (127500./6.15))) @ M.T
x = (T-1800.)*.001
# Most of the variation in red is described by the Wien term. Fit its
# residual and G/R, B/R to avoid loss of precision at lower temperatures.
base = 23000.*(1./1800.-1./T)
target = np.c_[np.log(rgb[:,0])-base, rgb[:,1:]/rgb[:,:1]]
coef = np.polynomial.polynomial.polyfit(x, target, 5)
v = np.polynomial.polynomial.polyval(x, coef).T
rebuilt = np.c_[np.ones(len(T)), v[:,1:]] * np.exp(base + v[:,0])[:,None]
print("Max. absolute RGB error / R", np.max(abs(rebuilt-rgb)/rgb[:,0:1],axis=0))
for i,c in enumerate(coef[::-1]):
    print("    vec3 v=" if i==0 else "    v=v*x+", "vec3("+",".join(f"{a:.8f}" for a in c)+");", sep="")

