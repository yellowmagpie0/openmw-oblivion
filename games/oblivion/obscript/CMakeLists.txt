# The inspector and the runtime share the language implementation.
add_library(oblivion-obscript STATIC
    ast.cpp ast.hpp
    builtinreferences.hpp
    compiler.cpp compiler.hpp
    corpus.cpp corpus.hpp
    lexer.cpp lexer.hpp
    nativevariables.hpp
    parser.cpp parser.hpp
    program.cpp program.hpp
    scda.cpp scda.hpp
    vm.cpp vm.hpp
)
target_link_libraries(oblivion-obscript PUBLIC components oblivion-conditions)
