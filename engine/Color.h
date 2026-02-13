#pragma once
#include <cstdint>

struct Color {
    uint8_t r = 255, g = 255, b = 255, a = 255;

    Color() = default;
    Color(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255)
        : r(r), g(g), b(b), a(a) {}

    static Color white()  { return {255, 255, 255}; }
    static Color black()  { return {0, 0, 0}; }
    static Color red()    { return {220, 50, 50}; }
    static Color green()  { return {50, 200, 50}; }
    static Color blue()   { return {50, 100, 220}; }
    static Color sky()    { return {135, 206, 235}; }
    static Color brown()  { return {139, 90, 43}; }
    static Color gray()   { return {140, 140, 140}; }
    static Color yellow() { return {255, 220, 50}; }

    // Team du Lundi palette
    static Color tdlOrange()     { return {255, 165, 30}; }
    static Color tdlYellow()     { return {255, 210, 0}; }
    static Color tdlPurple()     { return {100, 65, 165}; }    // Twitch purple
    static Color tdlDarkPurple() { return {55, 30, 100}; }
    static Color tdlPink()       { return {230, 80, 150}; }
    static Color tdlNightSky()   { return {25, 15, 55}; }
    static Color tdlDarkBlue()   { return {15, 10, 40}; }
    static Color tdlNeon()       { return {180, 100, 255}; }
    static Color tdlWarm()       { return {255, 130, 60}; }
};
