#!/usr/bin/env python3
"""The original's spline locator, sampled live, against ours step for step.

  loc_cmp.py <ac_transponder_probe output> <rest_probe --locator-log> [--from STEP] [--until STEP]

Both files hold `loc <step> <currentIndex> <normalizedPos bits> <offset bits>
<isOutsideLimits>` lines. The probe reads the locator inside a step the
counter already names, so its sample is ours after that step or after the
one before it; a sample counts as equal when it matches one of the two, bit
for bit. The probe reads the fields one by one while the physics writes
them: a sample whose every field matches one of the two, but not all the
same one, is counted as torn. --from / --until bound the steps (the respawn
starts the bit-exact window, the first lost packet whose inputs changed
ends it). Prints the counts and the first real differences.
"""

import sys


def read(path):
    out = {}
    for line in open(path, errors="replace"):
        if line.startswith("loc "):
            f = line.split()
            out[int(f[1])] = tuple(f[2:6])
    return out


def main():
    args = sys.argv[1:]
    bounds = {"--from": None, "--until": None}
    for k in bounds:
        if k in args:
            i = args.index(k)
            bounds[k] = int(args[i + 1])
            del args[i:i + 2]
    orig, ours = read(args[0]), read(args[1])
    same = prev = torn = differ = missing = 0
    shown = 0
    for step in sorted(orig):
        if bounds["--from"] is not None and step < bounds["--from"]:
            continue
        if bounds["--until"] is not None and step > bounds["--until"]:
            break
        v = orig[step]
        if step not in ours:
            missing += 1
            continue
        a, b = ours[step], ours.get(step - 1)
        if a == v:
            same += 1
        elif b == v:
            prev += 1
        elif b is not None and all(x == y or x == z for x, y, z in zip(v, a, b)):
            torn += 1
        else:
            differ += 1
            if shown < 10:
                print(f"step {step}: original {v}, ours {a} (before: {b})")
                shown += 1
    print(f"{same + prev + torn + differ} samples: {same} equal to ours after the step, {prev} to ours after the "
          f"step before, {torn} torn (each field from one of the two), {differ} differ; {missing} outside our log")
    return 0 if differ == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
