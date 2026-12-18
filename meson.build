project('plutobook', 'cpp', 'c',
    version: '0.21.0',
    license: 'MPL-2.0',
    meson_version: '>=0.64.0',
    default_options: ['cpp_std=c++20']
)

expat_dep = dependency('expat',
    required: true,
    version: '>=2.1.0',
    fallback: ['expat', 'expat_dep'],
    default_options: ['default_library=static']
)

icu_required_version = '>=57.0'
icuuc_dep = dependency('icu-uc',
    required: true,
    version: icu_required_version,
    default_options: ['default_library=static'],
    fallback: ['icu', 'icuuc_dep']
)

freetype_default_options = [
    'default_library=static',
    'harfbuzz=disabled',
    'brotli=enabled',
    'error_strings=true',
    'libpng:default_library=static',
    'google-brotli:default_library=static'
]

freetype_dep = dependency('freetype2',
    required: true,
    version: '>=9.7.3',
    default_options: freetype_default_options,
    fallback: ['freetype2', 'freetype_dep']
)

fontconfig_default_options = [
    'default_library=static',
    'doc=disabled',
    'tests=disabled',
    'tools=disabled',
    'xml-backend=expat'
]

fontconfig_dep = dependency('fontconfig',
    required: true,
    version: '>=2.12.5',
    default_options: fontconfig_default_options,
    fallback: ['fontconfig', 'fontconfig_dep']
)

harfbuzz_default_options = [
    'default_library=static',
    'glib=disabled',
    'gobject=disabled',
    'cairo=disabled',
    'icu=enabled',
    'freetype=enabled',
    'raster=disabled',
    'vector=disabled',
    'subset=disabled',
    'introspection=disabled',
    'tests=disabled',
    'docs=disabled',
    'utilities=disabled'
]

harfbuzz_dep = dependency('harfbuzz',
    required: true,
    version: '>=1.7.5',
    default_options: harfbuzz_default_options,
    fallback: ['harfbuzz', 'libharfbuzz_dep']
)

cairo_required_version = '>=1.15.10'
cairo_default_options = [
    'default_library=static',
    'freetype=enabled',
    'fontconfig=enabled',
    'png=enabled',
    'zlib=enabled',
    'glib=disabled',
    'tee=disabled',
    'xlib=disabled',
    'xcb=disabled',
    'tests=disabled',
    'pixman:default_library=static',
    'pixman:tests=disabled',
    'pixman:demos=disabled',
]

cairo_dep = dependency('cairo',
    required: true,
    version: cairo_required_version,
    default_options: cairo_default_options,
    fallback: ['cairo', 'libcairo_dep']
)

plutobook_deps = [
    expat_dep,
    icuuc_dep,
    freetype_dep,
    fontconfig_dep,
    harfbuzz_dep,
    cairo_dep
]

if icuuc_dep.type_name() == 'internal'
    plutobook_deps += dependency('icu-data').as_link_whole()
endif

cairo_required_features = [
    'cairo-pdf',
    'cairo-png',
    'cairo-ft',
    'cairo-fc'
]

foreach feature: cairo_required_features
    plutobook_deps += dependency(feature,
        required: true,
        version: cairo_required_version
    )
endforeach

curl_default_options = [
    'default_library=static',
    'ssl=enabled',
    'tool=disabled',
    'tests=disabled',
    'unittests=disabled',
    'openssl:default_library=static'
]

curl_dep = dependency('libcurl',
    required: get_option('curl'),
    version: '>=7.61.1',
    default_options: curl_default_options,
    fallback: ['curl', 'curl_dep']
)

plutobook_cpp_args = ['-DPLUTOBOOK_BUILD']

if curl_dep.found()
    plutobook_deps += [curl_dep]
    plutobook_cpp_args += ['-DPLUTOBOOK_HAS_CURL']
    if not get_option('autodetect-ca').disabled()
        plutobook_cpp_args += ['-DPLUTOBOOK_AUTODETECT_CA']
    endif
endif

jpeg_dep = dependency('libturbojpeg',
    required: true,
    default_options: ['default_library=static', 'tests=disabled', 'turbojpeg=enabled'],
    fallback: ['libjpeg-turbo', 'turbojpeg_dep']
)

if jpeg_dep.found()
    plutobook_deps += [jpeg_dep]
    plutobook_cpp_args += ['-DPLUTOBOOK_HAS_TURBOJPEG']
endif

webp_dep = dependency('libwebp',
    required: true,
    default_options: ['default_library=static'],
    fallback: ['libwebp', 'webp_dep']
)

if webp_dep.found()
    plutobook_deps += [webp_dep]
    plutobook_cpp_args += ['-DPLUTOBOOK_HAS_WEBP']
endif

libpng_dep = dependency('libpng',
    required: true,
    default_options: ['default_library=static'],
    fallback: ['libpng', 'libpng_dep']
)

zlib_dep = dependency('zlib',
    required: true,
    default_options: ['default_library=static'],
    fallback: ['zlib', 'zlib_dep']
)

c = meson.get_compiler('c')

plutogfx_deps = [
    harfbuzz_dep,
    cairo_dep,
    jpeg_dep,
    webp_dep,
    libpng_dep,
    zlib_dep
]

math_dep = c.find_library('m', required: false)
if math_dep.found()
    plutogfx_deps += [math_dep]
endif

plutogfx_c_args = []
if host_machine.endian() == 'big'
    plutogfx_c_args += ['-DPLUTOGFX_BIG_ENDIAN']
endif

plutogfx_sources = [
    'plutogfx/plutogfx-canvas.c',
    'plutogfx/plutogfx-color.c',
    'plutogfx/plutogfx-color-glyph.c',
    'plutogfx/plutogfx-error.c',
    'plutogfx/plutogfx-font.c',
    'plutogfx/plutogfx-font-subset.c',
    'plutogfx/plutogfx-image.c',
    'plutogfx/plutogfx-image-canvas.c',
    'plutogfx/plutogfx-matrix.c',
    'plutogfx/plutogfx-otsvg.c',
    'plutogfx/plutogfx-path.c',
    'plutogfx/plutogfx-pdf-canvas.c',
    'plutogfx/plutogfx-picture.c',
    'plutogfx/plutogfx-rect.c',
    'plutogfx/plutogfx-shader.c',
    'plutogfx/plutogfx-stream.c',
    'plutogfx/plutogfx-text.c'
]

plutogfx_lib = static_library('plutogfx', plutogfx_sources,
    dependencies: plutogfx_deps,
    c_args: plutogfx_c_args,
    override_options: ['c_std=gnu11'],
    gnu_symbol_visibility: 'hidden'
)

plutogfx_dep = declare_dependency(
    link_with: plutogfx_lib,
    include_directories: include_directories('plutogfx')
)

plutobook_deps += [plutogfx_dep]

plutobook_sources = [
    'source/graphics/color.cpp',
    'source/graphics/geometry.cpp',
    'source/graphics/graphicscontext.cpp',
    'source/graphics/textshape.cpp',

    'source/layout/blockbox.cpp',
    'source/layout/borderpainter.cpp',
    'source/layout/box.cpp',
    'source/layout/boxlayer.cpp',
    'source/layout/boxstyle.cpp',
    'source/layout/boxview.cpp',
    'source/layout/contentbox.cpp',
    'source/layout/flexiblebox.cpp',
    'source/layout/formcontrolbox.cpp',
    'source/layout/fragmentbuilder.cpp',
    'source/layout/inlinebox.cpp',
    'source/layout/linebox.cpp',
    'source/layout/linelayout.cpp',
    'source/layout/listitembox.cpp',
    'source/layout/multicolumnbox.cpp',
    'source/layout/pagebox.cpp',
    'source/layout/qrcodegen.c',
    'source/layout/replacedbox.cpp',
    'source/layout/svgboxmodel.cpp',
    'source/layout/svgcontainerbox.cpp',
    'source/layout/svggeometrybox.cpp',
    'source/layout/svglinelayout.cpp',
    'source/layout/svgreplacedbox.cpp',
    'source/layout/svgresourcebox.cpp',
    'source/layout/svgtextbox.cpp',
    'source/layout/tablebox.cpp',
    'source/layout/textbox.cpp',

    'source/resource/fontresource.cpp',
    'source/resource/imageresource.cpp',
    'source/resource/resource.cpp',
    'source/resource/textresource.cpp',
    'source/resource/ada.cpp',

    'source/counters.cpp',
    'source/cssparser.cpp',
    'source/cssproperty.cpp',
    'source/cssrule.cpp',
    'source/cssstylesheet.cpp',
    'source/csstokenizer.cpp',
    'source/document.cpp',
    'source/globalstring.cpp',
    'source/htmldocument.cpp',
    'source/htmlentityparser.cpp',
    'source/htmlparser.cpp',
    'source/htmltokenizer.cpp',
    'source/localedata.cpp',
    'source/plutobook.cc',
    'source/plutobook.cpp',
    'source/svgdocument.cpp',
    'source/svgproperty.cpp',
    'source/textbreakiterator.cpp',
    'source/xmldocument.cpp',
    'source/xmlparser.cpp'
]

plutobook_public_headers = [
    'include/plutobook.h',
    'include/plutobook.hpp'
]

plutobook_include_dirs = include_directories(
    'include',
    'source',
    'source/graphics',
    'source/layout',
    'source/resource'
)

cpp = meson.get_compiler('cpp')

plutobook_cpp_args += cpp.get_supported_arguments(
    '-Wno-sign-compare',
    '-Wno-unused-function',
    '-Wno-unused-variable',
    '-fvisibility=hidden',
    '-fvisibility-inlines-hidden',
    '-fno-exceptions'
)

plutobook_link_args = []
if host_machine.system() == 'darwin'
    plutobook_link_args += [
        '-Wl,-exported_symbol,_plutobook_*',
        '-Wl,-exported_symbol,__Z*9plutobook*'
    ]
else
    plutobook_link_args += cpp.get_supported_link_arguments('-Wl,--exclude-libs,ALL')
endif

plutobook_compile_args = []
if get_option('default_library') == 'static'
    plutobook_compile_args += ['-DPLUTOBOOK_BUILD_STATIC']
    plutobook_cpp_args += ['-DPLUTOBOOK_BUILD_STATIC']
endif

plutobook_lib = library('plutobook', plutobook_sources,
    include_directories: plutobook_include_dirs,
    version: meson.project_version(),
    dependencies: plutobook_deps,
    cpp_args: plutobook_cpp_args,
    link_args: plutobook_link_args,
    gnu_symbol_visibility: 'inlineshidden',
    install: true
)

plutobook_dep = declare_dependency(
    link_with: plutobook_lib,
    include_directories: include_directories('include'),
    compile_args: plutobook_compile_args
)

meson.override_dependency('plutobook', plutobook_dep)
install_headers(plutobook_public_headers, subdir: 'plutobook')

if not get_option('tools').disabled()
    subdir('tools')
endif

pkgmod = import('pkgconfig')
pkgmod.generate(plutobook_lib,
    name: 'PlutoBook',
    description: 'Paged HTML rendering library',
    filebase: 'plutobook',
    subdirs: 'plutobook',
    extra_cflags: plutobook_compile_args
)
