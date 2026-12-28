project('plutobook', 'cpp', 'c',
    version: '0.21.0',
    license: 'MPL-2.0',
    meson_version: '>=0.64.0',
    default_options: ['cpp_std=c++20']
)

c = meson.get_compiler('c')
cpp = meson.get_compiler('cpp')

zlib_dep = dependency('zlib',
    default_options: ['default_library=static'],
    fallback: ['zlib', 'zlib_dep']
)

libpng_dep = dependency('libpng',
    default_options: ['default_library=static'],
    fallback: ['libpng', 'libpng_dep']
)

brotlidec_dep = dependency('libbrotlidec',
    required: get_option('brotli'),
    default_options: ['default_library=static'],
    fallback: ['google-brotli', 'brotli_decoder_dep']
)

expat_dep = dependency('expat',
    version: '>=2.1.0',
    default_options: ['default_library=static'],
    fallback: ['expat', 'expat_dep']
)

icuuc_dep = dependency('icu-uc',
    version: '>=57.0',
    default_options: ['default_library=static'],
    fallback: ['icu', 'icuuc_dep']
)

jpeg_dep = dependency('libturbojpeg',
    version: '>=2.0.0',
    default_options: [
        'default_library=static',
        'tests=disabled',
        'turbojpeg=enabled'
    ],
    fallback: ['libjpeg-turbo', 'turbojpeg_dep']
)

webp_dep = dependency('libwebp',
    required: get_option('webp'),
    default_options: ['default_library=static'],
    fallback: ['libwebp', 'webp_dep']
)

harfbuzz_dep = dependency('harfbuzz',
    version: '>=7.0.0',
    default_options: [
        'default_library=static',
        'glib=disabled',
        'gobject=disabled',
        'cairo=disabled',
        'chafa=disabled',
        'icu=disabled',
        'freetype=disabled',
        'raster=disabled',
        'vector=disabled',
        'subset=disabled',
        'introspection=disabled',
        'tests=disabled',
        'docs=disabled',
        'utilities=disabled'
    ],
    fallback: ['harfbuzz', 'libharfbuzz_dep']
)

fontconfig_dep = dependency('fontconfig',
    required: get_option('fontconfig'),
    version: '>=2.12.5',
    default_options: [
        'default_library=static',
        'doc=disabled',
        'tests=disabled',
        'tools=disabled',
        'xml-backend=expat',
        'freetype2:default_library=static',
        'freetype2:harfbuzz=disabled'
    ],
    fallback: ['fontconfig', 'fontconfig_dep']
)

cairo_dep = dependency('cairo',
    required: get_option('cairo'),
    version: '>=1.15.10',
    default_options: [
        'default_library=static',
        'dwrite=disabled',
        'fontconfig=disabled',
        'freetype=disabled',
        'png=disabled',
        'quartz=disabled',
        'tee=disabled',
        'xcb=disabled',
        'xlib=disabled',
        'zlib=disabled',
        'tests=disabled',
        'lzo=disabled',
        'glib=disabled',
        'spectre=disabled',
        'symbol-lookup=disabled',
        'pixman:default_library=static',
        'pixman:tests=disabled',
        'pixman:demos=disabled'
    ],
    fallback: ['cairo', 'libcairo_dep']
)

curl_dep = dependency('libcurl',
    required: get_option('curl'),
    version: '>=7.61.1',
    default_options: [
        'default_library=static',
        'ssl=enabled',
        'tool=disabled',
        'tests=disabled',
        'unittests=disabled',
        'openssl:default_library=static'
    ],
    fallback: ['curl', 'curl_dep']
)

math_dep = c.find_library('m', required: false)

plutogfx_c_args = []
plutobook_cpp_args = ['-DPLUTOBOOK_BUILD']

if host_machine.endian() == 'big'
    plutogfx_c_args += ['-DPLUTOGFX_BIG_ENDIAN']
endif

if cairo_dep.found()
    plutogfx_c_args += ['-DPLUTOGFX_HAS_CAIRO']
    plutobook_cpp_args += ['-DPLUTOBOOK_HAS_CAIRO']
endif

if webp_dep.found()
    plutogfx_c_args += ['-DPLUTOGFX_HAS_WEBP']
    plutobook_cpp_args += ['-DPLUTOBOOK_HAS_WEBP']
endif

if brotlidec_dep.found()
    plutogfx_c_args += ['-DPLUTOGFX_HAS_BROTLI']
    plutobook_cpp_args += ['-DPLUTOBOOK_HAS_BROTLI']
endif

if fontconfig_dep.found()
    plutobook_cpp_args += ['-DPLUTOBOOK_HAS_FONTCONFIG']
endif

if curl_dep.found()
    plutobook_cpp_args += ['-DPLUTOBOOK_HAS_CURL']
    if not get_option('autodetect-ca').disabled()
        plutobook_cpp_args += ['-DPLUTOBOOK_AUTODETECT_CA']
    endif
endif

plutogfx_deps = [
    harfbuzz_dep,
    cairo_dep,
    jpeg_dep,
    webp_dep,
    libpng_dep,
    zlib_dep,
    brotlidec_dep,
    math_dep
]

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
    'plutogfx/plutogfx-text.c',
    'plutogfx/plutogfx-woff.c'
]

plutogfx_lib = static_library('plutogfx', plutogfx_sources,
    dependencies: plutogfx_deps,
    c_args: plutogfx_c_args,
    override_options: ['c_std=gnu11'],
    gnu_symbol_visibility: 'hidden'
)

plutogfx_dep = declare_dependency(
    link_with: plutogfx_lib,
    include_directories: include_directories('plutogfx'),
    dependencies: plutogfx_deps
)

plutobook_deps = [
    expat_dep,
    icuuc_dep,
    fontconfig_dep,
    curl_dep,
    plutogfx_dep
]

if icuuc_dep.type_name() == 'internal'
    plutobook_deps += dependency('icu-data').as_link_whole()
endif

plutobook_sources = [
    'source/graphics/color.cpp',
    'source/graphics/geometry.cpp',
    'source/graphics/graphicscontext.cpp',
    'source/graphics/textshape.cpp',

    'source/layout/backgroundpainter.cpp',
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
    'source/layout/styleimage.cpp',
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
    'source/resource/url.cpp',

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

plutobook_cpp_args += cpp.get_supported_arguments(
    '-Wno-sign-compare',
    '-Wno-unused-function',
    '-Wno-unused-variable',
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
