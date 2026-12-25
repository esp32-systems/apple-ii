# The picture

**`a2video`** turns a line's 40 bytes, and the auxiliary 40, into 560 dots. In colour, each dot's colour is from the four around it. It knows nothing of the switches : `PIC_TEXT40` and the rest say what each byte is.

- Each dot is two of the display's across, and four lines are fifteen. So it is 1120 by 720, in the middle of 1280 by 720.
- So **a line can be four of the display's**, not three. `display.c` has `ROW_LINES` for it. With 3, the board stopped at the first picture.
- A line that is the same as it was in the last frame isn't drawn again.
- A monitor that isn't colour shows the dots as they are.
