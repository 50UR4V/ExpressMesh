#pragma once

#include <Arduino.h>
#include <MeshCoreMesh.h>

struct ChannelDetails {
  mesh::GroupChannel channel;
  char name[32];
};
