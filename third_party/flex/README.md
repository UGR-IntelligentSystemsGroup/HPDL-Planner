# `third_party/flex/` — vendored `FlexLexer.h`

This folder holds `FlexLexer.h`, the flex C++ scanner base class header, copied
from the flex distribution (`FlexLexer`, `yyFlexLexer`, `yy_buffer_state`). It is
on the include path (`CMakeLists.txt` adds `third_party/flex/`) so the generated
`src/input/grammar/generated/lexer.cpp` and `src/input/hpdl/MyLexer.hh` compile
without installing flex or `libfl-dev`.

Do not edit it; to update, copy the header from the flex version that
`tools/regenerate_parser.sh` will use (flex 2.6.x is what the grammar output was
generated with).
