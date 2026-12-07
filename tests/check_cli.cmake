if(CASE STREQUAL "overwrite")
    set(input "GET name\nSET name Alexander\nGET name\nSET name Georgiy\nGET name\nSIZE\n")
    set(expected "(nil)\nOK\nAlexander\nOK\nGeorgiy\n1\n")
elseif(CASE STREQUAL "delete")
    set(input "SET name Alexander\nSET city Moscow\nEXISTS city\nDEL city\nEXISTS city\nGET city\nDEL city\nGET name\nSIZE\n")
    set(expected "OK\nOK\n1\n1\n0\n(nil)\n0\nAlexander\n1\n")
elseif(CASE STREQUAL "list_and_clear")
    set(input "SET name Alexander\nSET city Moscow\nKEYS\nSIZE\nCLEAR\nSIZE\nKEYS\nGET name\nGET city\n")
    set(expected "OK\nOK\ncity\nname\n(2 keys)\n2\nOK\n0\n(0 keys)\n(nil)\n(nil)\n")
elseif(CASE STREQUAL "invalid_input")
    set(input "   \n  sEt   name\tAlexander\nSET name\nSET name extra words\nGET name extra\nDEL name extra\nCLEAR extra\nNO_SUCH_COMMAND\ngEt name\nSIZE\n")
    set(expected "OK\nERR usage: SET <key> <value>\nERR usage: SET <key> <value>\nERR usage: GET <key>\nERR usage: DEL <key>\nERR usage: CLEAR\nERR unknown command\nAlexander\n1\n")
elseif(CASE STREQUAL "quit")
    set(input "SIZE\nQUIT\nSET ignored value\nSIZE\n")
    set(expected "0\nBye.\n")
else()
    message(FATAL_ERROR "Unknown test case: ${CASE}")
endif()

set(input_file "${CMAKE_CURRENT_BINARY_DIR}/${CASE}.input")
file(WRITE "${input_file}" "${input}")
execute_process(
    COMMAND "${EXECUTABLE}"
    INPUT_FILE "${input_file}"
    OUTPUT_VARIABLE actual
    ERROR_VARIABLE errors
    RESULT_VARIABLE status
    TIMEOUT 5
)

if(NOT status STREQUAL "0")
    message(FATAL_ERROR "CLI failed (${status}): ${errors}")
endif()
string(REPLACE "\r\n" "\n" actual "${actual}")
string(PREPEND expected "In-memory key-value store. Type HELP for commands.\n")
if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "Expected output:\n${expected}\nActual output:\n${actual}")
endif()
