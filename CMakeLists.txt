cmake_minimum_required(VERSION 3.22)
project(Slimoji VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)
find_package(Fcitx5Core 5.1.9 REQUIRED)
find_package(Fcitx5ModuleEmoji REQUIRED)
find_package(Fcitx5ModuleDBus REQUIRED)
find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets DBus)
find_package(KF6GlobalAccel REQUIRED)
find_package(KF6DBusAddons REQUIRED)
find_package(KF6WindowSystem REQUIRED)

add_library(slimoji-addon MODULE src/addon.cpp)
target_link_libraries(slimoji-addon PRIVATE
    Fcitx5::Core Fcitx5::Config Fcitx5::Module::Emoji Fcitx5::Module::DBus)
target_compile_options(slimoji-addon PRIVATE -Wall -Wextra -Wpedantic)
set_target_properties(slimoji-addon PROPERTIES OUTPUT_NAME slimoji CXX_VISIBILITY_PRESET hidden)

add_executable(slimoji src/picker.cpp)
target_link_libraries(slimoji PRIVATE Qt6::Widgets Qt6::DBus
    KF6::GlobalAccel KF6::DBusAddons KF6::WindowSystem)
target_compile_options(slimoji PRIVATE -Wall -Wextra -Wpedantic)

file(RELATIVE_PATH addon_dir "${FCITX_INSTALL_PREFIX}" "${FCITX_INSTALL_ADDONDIR}")
file(RELATIVE_PATH fcitx_data_dir "${FCITX_INSTALL_PREFIX}" "${FCITX_INSTALL_PKGDATADIR}")
install(TARGETS slimoji-addon LIBRARY DESTINATION "${addon_dir}")
install(TARGETS slimoji RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(FILES data/slimoji.conf DESTINATION "${fcitx_data_dir}/addon")
install(FILES data/inline-theme/theme.conf data/inline-theme/panel.png
    data/inline-theme/selection.png data/inline-theme/previous.png
    data/inline-theme/next.png data/inline-theme/checked.png
    data/inline-theme/submenu.png
    DESTINATION "${fcitx_data_dir}/themes/slimoji-command")
install(FILES data/org.slimoji.Slimoji.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
