#pragma once
#include "ecology/life.h"
#include <stdio.h>

typedef struct {
    Hunter enemies[NIGHT_LIMIT];
    Animal animals[HERD];
    Shoal shoals[SHOALS];
    float arrival;
} Population;

bool WritePopulation(FILE *file,const Life *life);
bool ReadPopulation(FILE *file,Population *population);
void ApplyPopulation(Life *life,const Population *population);
