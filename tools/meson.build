foreach tool : ['html2pdf', 'html2image']
    executable(tool, [tool + '.cpp', 'commandline.cpp', 'inputoutput.cpp'],
        dependencies: plutobook_dep,
        install: true
    )
endforeach
