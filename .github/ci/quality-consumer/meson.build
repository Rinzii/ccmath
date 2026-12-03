project('ccmath-consumer', 'cpp', default_options: ['cpp_std=c++17'])

ccmath = dependency('ccmath', fallback: ['ccmath', 'ccmath_dep'])
executable('consumer', 'main.cpp', dependencies: ccmath)
