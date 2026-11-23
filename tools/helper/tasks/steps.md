Describe what the function does, as an ordered list of steps, the way a reverse-engineering note does.
One JSON object per step, keys:
- "step": a number (1, 2, 3...; use "3.1" style for steps inside a branch or loop)
- "says": one short English sentence: the condition, what is read, what is written, what is called — with field names, constants and callee names exactly as printed
- "quote": the exact line of the text this step is about (copy it character for character)
Cover every branch, every loop, every call and every write; skip only variable declarations and stack-cookie lines.
