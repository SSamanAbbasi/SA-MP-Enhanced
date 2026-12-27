file(SHA256 "${PLUGIN}" digest)
file(WRITE "${OUTPUT}"
    "201 RCDATA \"${PLUGIN}\"\n"
    "202 RCDATA BEGIN \"${digest}\" END\n"
    "203 RCDATA \"${CMAKE_CURRENT_LIST_DIR}/../docs/RUNTIME_NOTICES.md\"\n")
