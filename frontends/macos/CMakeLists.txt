# The macOS frontend: AppKit, no toolkit dependencies beyond the system
# frameworks. The same app as frontends/gnome, built the way the family's
# other AppKit frontends are (fujinet-go-atari800-desktop's is the template).
#
# Written on Linux and never compiled on a Mac -- the macOS CI workflow is
# the first thing that will actually try it, on both an arm64 and an x86_64
# runner, and a failure there is real signal about this code.

if(NOT APPLE)
  message(STATUS "macos frontend: not a macOS build -- skipping")
  return()
endif()

enable_language(OBJC)

# The .icns has to be added as a SOURCE with MACOSX_PACKAGE_LOCATION so CMake
# copies it into the bundle, and MACOSX_BUNDLE_ICON_FILE names it for
# Info.plist.in's ${MACOSX_BUNDLE_ICON_FILE}. Neither alone is enough.
set(MSDOS_ICNS "${CMAKE_SOURCE_DIR}/data/icons/fujinet-go-msdos.icns")

# The licences, in the bundle's Resources: the GPL, and 86Box's.
configure_file("${BOX86_SOURCE_DIR}/COPYING"
               "${CMAKE_CURRENT_BINARY_DIR}/COPYING.86Box" COPYONLY)
set(MSDOS_BUNDLE_LICENSES
  "${CMAKE_SOURCE_DIR}/LICENSE"
  "${CMAKE_CURRENT_BINARY_DIR}/COPYING.86Box")

add_executable(fujinet-go-msdos-macos MACOSX_BUNDLE
  main.m
  AppDelegate.m
  DisplayView.m
  KeyForward.m
  controllers/ControllersWindow.m
  debugger/DebuggerWindow.m
  debugger/VideoTab.m
  SettingsWindow.m
  settings/SettingsForm.m
  settings/SettingsPanes.m
  settings/SettingsShell.m
  settings/SettingsTable.m
  help/HelpWindow.m
  "${MSDOS_ICNS}"
  ${MSDOS_BUNDLE_LICENSES}
)
set_source_files_properties("${MSDOS_ICNS}" ${MSDOS_BUNDLE_LICENSES} PROPERTIES
  MACOSX_PACKAGE_LOCATION "Resources")

set_target_properties(fujinet-go-msdos-macos PROPERTIES
  # The bundle is named for the product, not the target: "FujiNet Go
  # MS-DOS.app", which is what the packaging workflow refers to. It has to
  # agree with MACOSX_BUNDLE_EXECUTABLE_NAME, which names the binary inside.
  OUTPUT_NAME "FujiNet Go MS-DOS"
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
  MACOSX_BUNDLE_EXECUTABLE_NAME "FujiNet Go MS-DOS"
  MACOSX_BUNDLE_ICON_FILE "fujinet-go-msdos.icns"
  MACOSX_BUNDLE_BUNDLE_NAME "FujiNet Go MS-DOS"
  MACOSX_BUNDLE_GUI_IDENTIFIER "online.fujinet.go.msdos.macos"
  MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
  # 86Box's recompiler writes code at run time. Unsigned (and ad-hoc signed)
  # builds have no hardened runtime, so its MAP_JIT pages just work; a build
  # signed with --options runtime for notarisation needs the allow-jit
  # entitlement: codesign --entitlements frontends/macos/entitlements.plist.
  # (This property only reaches codesign under the Xcode generator.)
  XCODE_ATTRIBUTE_CODE_SIGN_ENTITLEMENTS "${CMAKE_CURRENT_SOURCE_DIR}/entitlements.plist")

target_include_directories(fujinet-go-msdos-macos PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(fujinet-go-msdos-macos PRIVATE msdos_session
  "-framework Cocoa"
  "-framework CoreVideo"    # CVDisplayLink: this platform's frame clock
  "-framework CoreGraphics" # CGAssociateMouseAndMouseCursorPosition: mouse capture
  "-framework QuartzCore"
  "-framework Metal"        # the picture is a texture on a CAMetalLayer
  "-framework UniformTypeIdentifiers"
  "-framework IOKit"
  "-framework Carbon")      # kVK_* virtual key codes
target_compile_options(fujinet-go-msdos-macos PRIVATE -Wall -Wextra
  -fobjc-arc)

install(TARGETS fujinet-go-msdos-macos BUNDLE DESTINATION .)

# Pack the FujiNet runtime into the bundle so the .app is self-contained.
# Everything goes BESIDE THE EXECUTABLE in Contents/MacOS, not into the
# Frameworks/Resources layout a Mac app would normally use, because that is
# where core/src/paths.c looks: it probes the executable's directory for
# libfujinet.dylib and takes the asset tree from its "fujinet" subdir (which
# main.m also hands the session as fujinet_runtime_src).
if(TARGET fujinet-runtime)
  add_dependencies(fujinet-go-msdos-macos fujinet-runtime)
  set(_exedir "$<TARGET_FILE_DIR:fujinet-go-msdos-macos>")
  add_custom_command(TARGET fujinet-go-msdos-macos POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${FUJINET_LIB}" "${_exedir}/"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${FUJINET_OUT}/data" "${_exedir}/fujinet/data"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${FUJINET_OUT}/SD" "${_exedir}/fujinet/SD"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${FUJINET_OUT}/fnconfig.ini" "${_exedir}/fujinet/"
    COMMENT "Packing the FujiNet runtime into the bundle"
    VERBATIM)
endif()

# The Settings window's panes: nothing cut off or overlapping. It leaves a
# picture of each in settings-pictures, which CI uploads.
add_executable(settings_test
  settings_test.m
  SettingsWindow.m
  settings/SettingsChecks.m
  settings/SettingsForm.m
  settings/SettingsPanes.m
  settings/SettingsShell.m
  settings/SettingsTable.m
  help/HelpWindow.m
)
target_link_libraries(settings_test PRIVATE msdos_session "-framework Cocoa")
target_include_directories(settings_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(settings_test PRIVATE -Wall -Wextra -fobjc-arc)
add_test(NAME settings COMMAND settings_test "${CMAKE_BINARY_DIR}/settings-pictures")
set_tests_properties(settings PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
