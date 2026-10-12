#pragma once
#include "approved_scene.hpp"
#include <initializer_list>
namespace mpsm_ui {
constexpr unsigned BootSplashVisibleMs=450;
inline ApprovedScene bootSplash(){
  ApprovedScene scene;scene.pageKey=0xffff;
  for(auto& tile:scene.tiles)tile.layout=TileLayout::Blank;
  scene.tiles[1].header("MPSM","Starting",Icon::Print,0,0);
  scene.tiles[3].label("MPSM");scene.tiles[3].layout=TileLayout::Character;
  for(unsigned index:{2u,4u,7u})scene.tiles[index]=scene.tiles[3];
  scene.tiles[5].label("Starting display UI");return scene;
}
}
