# Anything to Braille Translator

The translator component's `JSONSerializer` serializes Braille cell patterns as
a JSON array of integers (for example, `[1,3,255]`). The caller provides the
output buffer; its capacity includes space for the terminating null character.
If the buffer is too small, the result reports the required capacity and leaves
the output unchanged.
