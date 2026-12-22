# `third_party/` — third-party code

Code vendored into the repository so that building the planner needs no extra
packages beyond `cmake` and a C++ compiler.

| Folder | Contents |
|---|---|
| `flex/` | `FlexLexer.h`, the flex C++ scanner class header (vendor copy of the flex distribution's header), so the build does not require `libfl-dev`/`flex`. |

## Notes

- The planner builds with `src/` as the include root and finds `FlexLexer.h`
  through `third_party/flex/` (see `target_include_directories` in
  `CMakeLists.txt`).
- Flex/bison are only needed to *regenerate* the grammar
  (`tools/regenerate_parser.sh`), never to build.
