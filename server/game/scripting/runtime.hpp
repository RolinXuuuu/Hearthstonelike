#pragma once
#include "battle/program.hpp"

namespace ember {
std::shared_ptr<const SkillProgram> compileScript(const std::string& name,const std::string& source);
}
