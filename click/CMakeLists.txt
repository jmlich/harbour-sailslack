set(DESKTOP_FILE_NAME harbour-sailslack.desktop)

# The minimum SDK framework for the manifest: Clickable sets SDK_FRAMEWORK
if(DEFINED ENV{SDK_FRAMEWORK})
    set(CLICK_FRAMEWORK "$ENV{SDK_FRAMEWORK}")
else()
    set(CLICK_FRAMEWORK "ubuntu-sdk-20.04")
endif()

set(CLICK_FRAMEWORK_BASE "@CLICK_FRAMEWORK_BASE@") # Clickable replaces this value, not CMake

# The target architecture for the manifest
if(DEFINED ENV{ARCH})
    set(CLICK_ARCH "$ENV{ARCH}")
else()
    execute_process(
        COMMAND dpkg-architecture -qDEB_HOST_ARCH
        OUTPUT_VARIABLE CLICK_ARCH
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
endif()

configure_file(manifest.json.in ${CMAKE_CURRENT_BINARY_DIR}/manifest.json)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/manifest.json DESTINATION ${CMAKE_INSTALL_PREFIX})
install(FILES
    ${DESKTOP_FILE_NAME}
    harbour-sailslack.apparmor
    harbour-sailslack.url-dispatcher
    push-helper.apparmor
    push-helper.json
    harbour-sailslack.accounts
    account.accounts
    account.apparmor
    sailslack-poll.apparmor
    sailslack-poll.json
    DESTINATION /)
install(DIRECTORY account DESTINATION /)

# The push service shows a notification only through a helper in the package
add_executable(push-helper push-helper.cpp)
install(TARGETS push-helper RUNTIME DESTINATION /)

# lomiri-account-polld starts it every 5 minutes, also while the phone sleeps; the poll hook and the app register it
find_package(Qt5 COMPONENTS Core Network REQUIRED)
add_executable(sailslack-poll sailslack-poll.cpp)
target_link_libraries(sailslack-poll Qt5::Core Qt5::Network)
install(TARGETS sailslack-poll RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
