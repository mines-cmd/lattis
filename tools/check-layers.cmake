# Fails when a lower folder of src/ includes from one it mustn't: core/, theme/, steam/ and heroic/
# take nothing from library/, and steam/ and heroic/ don't include each other, apart from the
# includes listed in `allowed`. The layer_check target runs it on every build; by hand:
# cmake -P tools/check-layers.cmake
cmake_minimum_required(VERSION 3.21)

get_filename_component(src "${CMAKE_CURRENT_LIST_DIR}/../src" ABSOLUTE)

set(allowed "heroic/heroicpresets.h -> steam/steampresets.h")
set(broken "")

foreach(folder core theme steam heroic)
    file(GLOB_RECURSE files "${src}/${folder}/*.h" "${src}/${folder}/*.cpp")
    foreach(path IN LISTS files)
        get_filename_component(dir "${path}" DIRECTORY)
        file(RELATIVE_PATH from "${src}" "${path}")
        file(STRINGS "${path}" lines REGEX "^[ \t]*#[ \t]*include[ \t]*[\"<]")
        foreach(line IN LISTS lines)
            string(REGEX REPLACE "^[^\"<]*[\"<]([^\">]+).*$" "\\1" name "${line}")
            # Found the way the build finds it: beside the file, else from src/ or by its name in one
            # of src/'s folders, which are all include paths.
            if(EXISTS "${dir}/${name}")
                set(headers "${dir}/${name}")
            else()
                file(GLOB headers "${src}/${name}" "${src}/*/${name}")
            endif()
            foreach(header IN LISTS headers)
                get_filename_component(header "${header}" ABSOLUTE)
                file(RELATIVE_PATH to "${src}" "${header}")
                string(REGEX REPLACE "/.*" "" target "${to}")
                if(target STREQUAL "library"
                   OR (folder STREQUAL "steam" AND target STREQUAL "heroic")
                   OR (folder STREQUAL "heroic" AND target STREQUAL "steam"))
                    if(NOT "${from} -> ${to}" IN_LIST allowed)
                        string(APPEND broken "\n  src/${from} includes src/${to}")
                    endif()
                endif()
            endforeach()
        endforeach()
    endforeach()
endforeach()

if(broken)
    message(FATAL_ERROR "Includes that go against the folders' layers:${broken}")
endif()
