cmake_minimum_required(VERSION 3.21)
project(synapse VERSION 1.0.0 LANGUAGES CXX)

include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Network WebSockets Qml Quick QuickControls2 LinguistTools)

add_library(synapse_core STATIC
    src/core/ApiError.h src/core/Async.h src/core/Jwt.h src/core/Json.h
    src/core/HttpClient.h src/core/HttpClient.cpp
    src/core/SocketIoClient.h src/core/SocketIoClient.cpp
    src/data/Dtos.h src/data/Dtos.cpp
    src/data/Api.h src/data/Api.cpp
    src/data/Realtime.h src/data/Realtime.cpp
    src/core/CredentialStore.h src/core/CredentialStore.cpp
    src/core/AppSettings.h
    src/state/TimeFormat.h
    src/state/ThemeStore.h src/state/ThemeStore.cpp
    src/state/ListModels.h src/state/ListModels.cpp
    src/state/MessageModel.h src/state/MessageModel.cpp
    src/state/ChatSession.h src/state/ChatSession.cpp
    src/state/ChatStore.h src/state/ChatStore.cpp
    src/state/AuthController.h src/state/AuthController.cpp
)
target_include_directories(synapse_core PUBLIC src)
target_link_libraries(synapse_core PUBLIC Qt6::Core Qt6::Gui Qt6::Network Qt6::WebSockets)
target_compile_options(synapse_core PUBLIC -Wall -Wextra)

option(SYNAPSE_USE_KEYCHAIN "Store the session in the system keyring via QtKeychain" ON)
if(SYNAPSE_USE_KEYCHAIN)
    find_package(Qt6Keychain REQUIRED)
    target_link_libraries(synapse_core PUBLIC Qt6Keychain::Qt6Keychain)
    target_compile_definitions(synapse_core PUBLIC SYNAPSE_HAVE_KEYCHAIN)
endif()

# --- The application ------------------------------------------------------------
qt_add_library(synapse_app STATIC
    src/app/App.h src/app/App.cpp
    src/app/AvatarProvider.h src/app/AvatarProvider.cpp
)
qt_add_qml_module(synapse_app
    URI Synapse
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Synapse
    QML_FILES
        qml/Main.qml qml/Avatar.qml qml/Toast.qml
        qml/LoginPage.qml qml/ConversationsPage.qml qml/NewChatDialog.qml
        qml/ChatPage.qml qml/NotificationsPage.qml qml/ProfilePage.qml
        qml/SettingsPage.qml qml/SessionsDialog.qml qml/DeleteAccountDialog.qml
)
target_link_libraries(synapse_app PUBLIC synapse_core Qt6::Quick Qt6::QuickControls2 Qt6::Qml)

qt_add_executable(synapse src/main.cpp)
target_compile_definitions(synapse PRIVATE SYNAPSE_VERSION="${PROJECT_VERSION}")
target_link_libraries(synapse PRIVATE synapse_app)

# Translations: `cmake --build build --target update_translations` refreshes the .ts files.
qt_add_translations(synapse
    TS_FILES translations/synapse_en.ts
    RESOURCE_PREFIX /i18n
    SOURCES ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/qml
)

install(TARGETS synapse RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/org.synapse.Synapse.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/org.synapse.Synapse.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

option(SYNAPSE_BUILD_TESTS "Build tests" ON)
if(SYNAPSE_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)
    function(synapse_test name)
        add_executable(test_${name} tests/test_${name}.cpp)
        target_include_directories(test_${name} PRIVATE tests)
        target_link_libraries(test_${name} PRIVATE synapse_core Qt6::Test ${ARGN})
        add_test(NAME ${name} COMMAND test_${name})
        set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
    endfunction()
    synapse_test(backend_contract)
    synapse_test(chat_logic)
    synapse_test(app_smoke synapse_app)
endif()

