add_library(
  barelymusicianunity ${BARELYMUSICIAN_PLUGIN_LIBRARY_TYPE}
  unity.cpp
)
if(IOS)
  target_link_libraries(
    barelymusicianunity PUBLIC
    barelymusician
  )
else()
  target_link_libraries(
    barelymusicianunity PUBLIC
    $<LINK_LIBRARY:WHOLE_ARCHIVE,barelymusician>
  )
endif()
if(ANDROID)
  target_link_options(
    barelymusicianunity PUBLIC
    -ldl
    -lm
    "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/unity_android.lds"
    -z defs
  )
endif()

function(package_barelymusicianunity)
  set(PLUGINS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Assets/BarelyMusician/Plugins)
  if(IOS)
    # The release package cannot include an xcframework, so only build the device library.
    if(NOT CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
      add_custom_command(
        TARGET barelymusicianunity POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory ${PLUGINS_DIR}/iOS
        COMMAND xcrun libtool -static -o ${PLUGINS_DIR}/iOS/libbarelymusicianunity.a
        $<TARGET_FILE:barelymusicianunity>
        $<TARGET_FILE:barelymusician>
      )
    endif()
  else()
    if(ANDROID)
      set(PLUGIN_DEST_PATH ${PLUGINS_DIR}/Android/libs/${ANDROID_ABI}/libbarelymusicianunity.so)
    elseif(APPLE)
      set(PLUGIN_DEST_PATH ${PLUGINS_DIR}/x86_64/libbarelymusicianunity.dylib)
      set(SIGN_COMMAND COMMAND codesign --force --sign - ${PLUGIN_DEST_PATH})
    elseif(WIN32)
      set(PLUGIN_DEST_PATH ${PLUGINS_DIR}/x86_64/barelymusicianunity.dll)
    elseif(UNIX)
      set(PLUGIN_DEST_PATH ${PLUGINS_DIR}/x86_64/libbarelymusicianunity.so)
    else()
      message(FATAL_ERROR "Unsupported Unity platform")
    endif()
    add_custom_command(
      TARGET barelymusicianunity POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory ${PLUGINS_DIR}
      COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:barelymusicianunity> ${PLUGIN_DEST_PATH}
      ${SIGN_COMMAND}
    )
  endif()
endfunction()
package_barelymusicianunity()
