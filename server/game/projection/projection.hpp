#pragma once
#include "battle/core/game.hpp"
#include "game.pb.h"
namespace ember {
wire::View project(const State&,const Bundle&,int side,const Events&);
void catalogue(const Bundle&,wire::Reply&);
}
