#pragma once
#include "dependencies/pugixml/src/pugixml.hpp"
#include <fstream>
#include <iostream>
#include <list>
#include <vector>

enum class NodeType
{
	Normal,
	Section,
	SectionMap,
};

class SerializeNode
{
  public:
	std::string name;
	NodeType type = NodeType::Normal;
	SerializeNode(std::string name) : name(name) {}
};

class SerializeObject
{
  public:
	std::string name;
	std::list<std::pair<std::string, SerializeNode>> members;
	SerializeObject(std::string name) : name(name) {}
	bool external = false;
	bool full = false;
};

class SerializeEnum
{
  public:
	std::string name;
	bool external = false;
	std::list<std::string> values;
};

class StateDefinition
{
  public:
	std::vector<SerializeObject> objects;
	std::vector<SerializeEnum> enums;
};

bool readXml(std::istream &in, StateDefinition &state);
