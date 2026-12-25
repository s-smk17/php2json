# минимальная необходимая версия CMake
cmake_minimum_required(VERSION 3.10)

# название проекта и язык программирования C++
project(php2json CXX)

# используем стандарт C++17
set(CMAKE_CXX_STANDARD 17)

# требуем поддержку этого стандарта компилятором
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# по умолчанию собираем оптимизированную версию программы
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# настройки для разных компиляторов
if(MSVC)
  # компилятор Microsoft, UTF-8 и предупреждения
  add_compile_options(/utf-8 /W4)
else()
  # предупреждения для GCC и Clang
  add_compile_options(-Wall -Wextra -pedantic)
endif()

# создаем исполняемый файл из трех исходных файлов
add_executable(php2json src/main.cpp src/lexer.cpp src/parser.cpp)
