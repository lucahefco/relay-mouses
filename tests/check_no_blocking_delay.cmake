if(NOT DEFINED ROOT OR NOT IS_DIRECTORY "${ROOT}")
  message(FATAL_ERROR "Firmware root does not exist: ${ROOT}")
endif()

file(GLOB_RECURSE FIRMWARE_SOURCES
     "${ROOT}/*.ino"
     "${ROOT}/*.cpp"
     "${ROOT}/*.h")

foreach(SOURCE_FILE IN LISTS FIRMWARE_SOURCES)
  file(READ "${SOURCE_FILE}" SOURCE_TEXT)
  string(REGEX MATCH "(^|[^A-Za-z0-9_])delay[ \t\r\n]*\\(" BLOCKING_DELAY
         "${SOURCE_TEXT}")
  if(BLOCKING_DELAY)
    message(FATAL_ERROR
            "Blocking delay() call found in firmware source: ${SOURCE_FILE}")
  endif()
endforeach()

message(STATUS "PASS: no blocking delay() calls in firmware source")
