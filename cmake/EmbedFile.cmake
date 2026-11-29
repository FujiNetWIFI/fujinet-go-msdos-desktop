# cmake -DIN=<file> -DOUT=<file.c> -DNAME=<symbol> -P EmbedFile.cmake
#
# Writes a C array of IN's bytes: const unsigned char NAME[] and
# const unsigned NAME_size.
file(READ "${IN}" _hex HEX)
string(LENGTH "${_hex}" _len)
math(EXPR _size "${_len} / 2")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _bytes "${_hex}")
string(REGEX REPLACE "((0x..,){16})" "\\1\n    " _bytes "${_bytes}")
file(WRITE "${OUT}"
  "/* Generated from ${IN} by cmake/EmbedFile.cmake. */\n"
  "const unsigned char ${NAME}[] = {\n    ${_bytes}\n};\n"
  "const unsigned ${NAME}_size = ${_size};\n")
