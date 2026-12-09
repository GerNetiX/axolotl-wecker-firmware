#pragma once
#include <array>
#include <cstdint>
namespace PipeLevels {
constexpr uint8_t north=1,east=2,south=4,west=8;
constexpr uint8_t rotate(uint8_t value){return ((value<<1)&15)|(value>>3);}
struct Route {uint8_t size,count;std::array<uint8_t,36> cells;};
inline constexpr std::array<Route,10> routes{{
 {3,3,{0,3,6}},
 {3,5,{0,1,4,3,6}},
 {4,6,{0,1,5,4,8,12}},
 {4,8,{0,1,2,6,5,9,8,12}},
 {4,12,{0,1,2,3,7,6,5,9,10,14,13,12}},
 {5,15,{0,1,2,7,6,5,10,11,12,13,18,17,16,15,20}},
 {5,19,{0,1,2,3,4,9,8,7,6,11,12,13,14,19,18,17,16,15,20}},
 {5,25,{0,1,2,3,4,9,8,7,6,5,10,11,12,13,14,19,24,23,18,17,22,21,16,15,20}},
 {6,26,{0,1,2,3,4,5,11,10,9,8,7,6,12,13,14,15,16,17,23,22,21,20,19,18,24,30}},
 {6,36,{0,1,7,6,12,13,19,18,24,25,26,20,14,8,2,3,9,15,21,27,28,22,16,10,4,5,11,17,23,29,35,34,33,32,31,30}}
}};
constexpr uint8_t direction(unsigned from,unsigned to,unsigned size){
 return to+size==from ? north : to==from+size ? south : to+1==from ? west : east;
}
constexpr bool validRoutes(){
 for(const auto& route:routes){
  if(route.cells[0]!=0 || route.cells[route.count-1]!=(route.size-1)*route.size)return false;
  uint64_t seen=0;
  for(unsigned i=0;i<route.count;++i){
   unsigned cell=route.cells[i];if(cell>=route.size*route.size || (seen&(1ULL<<cell)))return false;seen|=1ULL<<cell;
   if(i){int a=route.cells[i-1],b=cell;int dr=a/route.size-b/route.size,dc=a%route.size-b%route.size;if((dr<0?-dr:dr)+(dc<0?-dc:dc)!=1)return false;}
  }
 }
 return true;
}
static_assert(validRoutes(),"Each level needs a continuous non-repeating route between its terminals");
struct Board {uint8_t size;std::array<uint8_t,36> tiles{};};
inline Board initial(unsigned level){
 const auto& route=routes[level%routes.size()];Board board{route.size,{}};
 // Early boards have blocked spare cells; later boards add decoy pipes.
 for(unsigned i=0;i<route.size*route.size;++i)board.tiles[i]=level<2 ? 0 : (i+level)%3 ? north|south : north|east;
 for(unsigned i=0;i<route.count;++i){
  unsigned cell=route.cells[i];
  board.tiles[cell]=(i ? direction(cell,route.cells[i-1],route.size) : west) |
                   (i+1<route.count ? direction(cell,route.cells[i+1],route.size) : west);
 }
 for(unsigned i=0;i<route.size*route.size;++i)for(unsigned r=0;r<1+(i*7+level*3)%3;++r)board.tiles[i]=rotate(board.tiles[i]);
 return board;
}
}
