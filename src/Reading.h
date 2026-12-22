// Reading.h - turns the plain text of a step into words a screen reader can speak.
//   "dy/dx = 2y/x"  ->  "d y by d x equals 2 y over x"
#pragma once
#include <string>

namespace ot {

// param: the letter the user chose for the family parameter (it is read letter by letter, like x and y).
std::string plainEnglish(const std::string& math, char param = 'c');

}  // namespace ot
