# Models are provisioned at build time only. An offline build can use pre-staged
# files or disable vision and keep mapped and procedural scenery.
option(MAPWALKER_VISION "Classify streets locally with CLIP" ${WIN32})
if(NOT MAPWALKER_VISION)
  return()
endif()

function(scenery_asset file url sha)
  if(NOT EXISTS "${file}")
    file(DOWNLOAD "${url}" "${file}.partial" TLS_VERIFY ON EXPECTED_HASH SHA256=${sha} SHOW_PROGRESS)
    file(RENAME "${file}.partial" "${file}")
  endif()
  file(SHA256 "${file}" actual)
  if(NOT actual STREQUAL sha)
    message(FATAL_ERROR "Unexpected hash for ${file}")
  endif()
endfunction()

set(ORT_ROOT "" CACHE PATH "Directory containing ONNX Runtime include and lib")
if(NOT ORT_ROOT AND WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT CMAKE_SYSTEM_PROCESSOR MATCHES "ARM|arm")
  scenery_asset("${CMAKE_BINARY_DIR}/ort.zip"
    https://github.com/microsoft/onnxruntime/releases/download/v1.22.0/onnxruntime-win-x64-1.22.0.zip
    174c616efc0271194488642a72f1a514e01487da4dfe84c49296d66e40ebe0da)
  set(ORT_ROOT "${CMAKE_BINARY_DIR}/ort/onnxruntime-win-x64-1.22.0")
  if(NOT EXISTS "${ORT_ROOT}/lib/onnxruntime.dll")
    file(ARCHIVE_EXTRACT INPUT "${CMAKE_BINARY_DIR}/ort.zip" DESTINATION "${CMAKE_BINARY_DIR}/ort")
  endif()
endif()
find_path(ORT_INCLUDE onnxruntime_cxx_api.h HINTS "${ORT_ROOT}/include" REQUIRED)
find_library(ORT_LIBRARY onnxruntime HINTS "${ORT_ROOT}/lib" REQUIRED)
scenery_asset("${CMAKE_BINARY_DIR}/vision.onnx"
  https://huggingface.co/Xenova/clip-vit-base-patch32/resolve/main/onnx/vision_model_quantized.onnx
  583fd1110a514667812fee7d684952aaf82a99b959760c8d7dca7e0ab9839299)
target_include_directories(MapWalker PRIVATE "${ORT_INCLUDE}")
target_link_libraries(MapWalker PRIVATE "${ORT_LIBRARY}")
target_compile_definitions(MapWalker PRIVATE MAPWALKER_VISION)
set(vision_files "${CMAKE_BINARY_DIR}/vision.onnx" "${CMAKE_CURRENT_SOURCE_DIR}/assets/scenery.bin"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/CLIP-LICENSE")
if(WIN32)
  list(APPEND vision_files "${ORT_ROOT}/lib/onnxruntime.dll" "${ORT_ROOT}/LICENSE" "${ORT_ROOT}/ThirdPartyNotices.txt")
endif()
add_custom_target(SceneryAssets
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${vision_files} "$<TARGET_FILE_DIR:MapWalker>"
  VERBATIM)
add_dependencies(MapWalker SceneryAssets)
