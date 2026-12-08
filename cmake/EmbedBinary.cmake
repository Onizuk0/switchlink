file(READ "${INPUT}" HEX_CONTENT HEX)
string(LENGTH "${HEX_CONTENT}" HEX_LEN)
math(EXPR BYTE_LEN "${HEX_LEN} / 2")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," C_ARRAY "${HEX_CONTENT}")
file(WRITE "${OUTPUT}"
"#include <stddef.h>\n"
"const unsigned char ${SYMBOL}[] = { ${C_ARRAY} };\n"
"const size_t ${SYMBOL}_size = ${BYTE_LEN};\n"
)
