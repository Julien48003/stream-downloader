# Copies optional runtime helpers (yt-dlp, ffmpeg) next to the application.
# Missing tools are not a build error: the application reports the missing
# component at runtime and the fetch-tools script can install it.

if(NOT DEFINED TOOLS_SOURCE OR NOT DEFINED TOOLS_DESTINATION)
    message(FATAL_ERROR "CopyRuntimeTools.cmake requires TOOLS_SOURCE and TOOLS_DESTINATION")
endif()

foreach(_tool yt-dlp.exe ffmpeg.exe ffprobe.exe)
    if(EXISTS "${TOOLS_SOURCE}/${_tool}")
        execute_process(
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${TOOLS_SOURCE}/${_tool}"
                "${TOOLS_DESTINATION}/${_tool}"
            RESULT_VARIABLE _copy_result
        )
        if(NOT _copy_result EQUAL 0)
            message(WARNING "Could not copy ${_tool} to ${TOOLS_DESTINATION}")
        endif()
    endif()
endforeach()
