project(
    'dlaunch',
    'c',
    version: '0.1.0',
    license: 'GPL-3.0-or-later',
    meson_version: '>=1.0.0',
    default_options: ['c_std=c11', 'warning_level=3', 'buildtype=release'],
)

cc = meson.get_compiler('c')
add_project_arguments(cc.get_supported_arguments('-Wshadow', '-Wno-unused-parameter'), language: 'c')

datadir = get_option('prefix') / get_option('datadir')

sdl3 = dependency('sdl3', version: '>=3.4')
sdl3_ttf = dependency('sdl3-ttf', version: '>=3.2')

sources = files(
    'src/main.c',
    'src/app.c',
    'src/archive.c',
    'src/util.c',
    'src/ini.c',
    'src/wad.c',
    'src/ports.c',
    'src/config.c',
    'src/profile.c',
    'src/library.c',
    'src/stores.c',
    'src/records.c',
    'src/launch.c',
    'src/dialogs.c',
    'src/fetch.c',
    'src/font.c',
    'src/gamepad.c',
    'src/ui.c',
    'src/titlebar.c',
    'src/window_state.c',
    'src/icon.c',
    'src/idgames.c',
    'src/images.c',
    'src/inflate.c',
    'src/view_launch.c',
    'src/view_media.c',
    'src/view_shots.c',
    'src/view_library.c',
    'src/view_ports.c',
    'src/view_demos.c',
    'src/view_idgames.c',
    'src/view_settings.c',
    'src/notices.c',
    'src/install.c',
)

executable(
    'dlaunch',
    sources,
    dependencies: [sdl3, sdl3_ttf],
    c_args: [
        '-DDLAUNCH_VERSION="@0@"'.format(meson.project_version()),
        '-DDLAUNCH_DATADIR="@0@"'.format(datadir / 'dlaunch'),
    ],
    install: true,
)

install_subdir('assets/fonts', install_dir: datadir / 'dlaunch', strip_directory: false)
install_subdir('assets/licenses', install_dir: datadir / 'dlaunch', strip_directory: false)
install_data('data/dlaunch.svg', install_dir: datadir / 'icons/hicolor/scalable/apps')
install_data('data/dlaunch.desktop', install_dir: datadir / 'applications')
