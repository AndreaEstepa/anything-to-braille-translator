# Anything to Braille Translator

The translator component's `JSONSerializer` serializes Braille cell patterns as
a JSON array of integers (for example, `[1,3,255]`). The caller provides the
output buffer; its capacity includes space for the terminating null character.
If the buffer is too small, the result reports the required capacity and leaves
the output unchanged.

## Component layout

The ESP-IDF `translator` component keeps public headers grouped by responsibility
under `a2b/`:

- `core/`: shared value types such as `BrailleCell`
- `encoding/`: text encoding interfaces and implementations
- `translation/`: Braille translation interface and translators
- `serialization/`: output serialization interfaces and implementations
- `hardware/`: display actuator interface

Implementation files live under matching directories in
`a2b/components/translator/src/`. Include public headers by their package path,
for example `#include "a2b/encoding/UTF8.hpp"`.
