#include "calendar.h"
#include <iostream>
#include <cstdio>
int main(){std::string line;while(std::getline(std::cin,line)){frame::Date d;sscanf(line.c_str(),"%d-%d-%d",&d.year,&d.month,&d.day);std::cout<<frame::lunarText(d)<<"|"<<frame::solarTerm(d)<<"\n";}}
