// The steps that put the art files into the rules database.
#pragma once
#include <list>
#include <string>
#include <vector>
#include "art_xml.h"
namespace Database { class Connection; }

typedef std::list<XmlDocument_004fed30> XmlDocuments;

// Files that can't be read are left out.
void LoadXmlDocuments(const std::vector<std::string>& files, XmlDocuments& documents);
void LoadUnitArt(const std::vector<std::string>& files, Database::Connection& database);
