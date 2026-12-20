# Exercise 3: biquad design and processing

**Spec:** `engine/src/dsp/sf_biquad.h`. **Source:** Robert Bristow-Johnson, "Cookbook formulae
for audio EQ biquad filter coefficients" (W3C hosts a copy: search "Audio EQ Cookbook").
Use the cookbook formulas for peaking, lowShelf, highShelf, LPF and HPF, Q form.

## Part A: design (control thread)

- Compute the intermediate values (`A`, `w0`, `cos w0`, `sin w0`, `alpha`) once, then the six
  raw coefficients for the type, then divide everything by `a0`.
- Validate every argument as the header says, *before* writing to `*out`. The test checks
  that `*out` is untouched on error.
- Watch the sign convention: the header's `H(z)` has `+ a1 z^-1` in the denominator,
  same as the cookbook.

## Part B: process (RT thread)

- Transposed Direct Form II, equations are in the header.
- Load `s1`, `s2` into locals before the loop and store them back after. Why does this matter
  for speed (think about aliasing between `out` and `st`)?
- Work in `double` internally, convert to `float` only when writing `out[i]`. The engine
  builds with `-Wdouble-promotion -Wconversion`, so every conversion is written out.

## Think about these

1. Why is TDF-II preferred over Direct Form I in floating point, and over Direct Form II?
   (Hint: number of state variables, and internal signal levels.)
2. A 30 Hz shelf at 48 kHz: where are the poles? Why does float state hurt there?
3. The stability test checks `|a2| < 1` and `|a1| < 1 + a2`. Derive that from the roots of
   `z^2 + a1 z + a2`.
4. Changing coefficients while the state keeps running can click for big jumps. Where in the
   chain does that happen, and what are two ways to fix it? (We'll pick one in Milestone 4.)

## Done when

- `ctest --preset debug -R biquad` passes, then `test_chain` passes too.
- Try it by ear:
  ```bash
  ./build/debug/tools/sf-offline/sf-offline --peq lowshelf:120:0.7:6 in.wav out.wav
  ```
