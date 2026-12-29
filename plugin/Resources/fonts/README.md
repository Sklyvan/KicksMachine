# Bundled fonts

Archivo Black 1.006 (names and titles) and Inter 4.001 (text and values), both SIL OFL 1.1 without a reserved font name, so a subset may keep the name. Rows in `docs/LICENSES.md`.

Source: the npm packages `@expo-google-fonts/archivo-black` 0.4.1 and `@expo-google-fonts/inter` 0.4.3 (`npm pack <name>@<version>`). The licence texts are their `LICENSE_FONT` files.

Subset to Latin with fonttools, once per file:

```
pyftsubset <in>.ttf --output-file=<out>.ttf --no-hinting --desubroutinize --name-IDs='*' \
  --layout-features='kern,mark,mkmk,ccmp,locl,tnum,case,calt,liga' \
  --unicodes='U+0020-007E,U+00A0-017F,U+2013,U+2018-201A,U+201C-201E,U+2022,U+2026,U+2032,U+2033,U+20AC,U+2122,U+2190-2193,U+2212,U+00D7'
```

`tnum` must stay: values are drawn with digits of one width, and `plugin/mockups/tests/test_ui_fonts.cpp` measures it.
