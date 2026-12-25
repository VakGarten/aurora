#pragma once
#include "comum.h"
#include "entrada.h"

int run(const std::vector<std::wstring>& args);

namespace sistema {
struct Stick { bool here = false; V2 lean; bool held[ACT_COUNT] = {}; };

std::wstring program();
const uint8_t* map(const std::wstring& path, uint64_t& size);
bool unpack(const uint8_t* from, size_t n, std::string& to);
std::wstring data_folder();
std::wstring godot_folder();
void alert(const std::string& text);
void trace(const std::string& text);

bool open(std::string& error);
void show();
void pump();
bool resized();
bool minimized();
V2i size();
void close();
Stick gamepad();

bool gl_start(bool debug, std::string& error);
void* gl_find(const char* name);
void gl_swap(bool vsync);
void gl_stop();

void* vk_start();
const char* vk_extension();
void* vk_surface(void* find, void* instance);
void vk_stop();
}
