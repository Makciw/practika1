#ifndef QUERY_H
#define QUERY_H

#include "Database.h"
#include <regex>
#include <functional>
#include <sstream>
#include <cctype>
#include <iostream>

void validateWhereConditions(ExpressionNode* node, const DatabaseSchema& schema);
Vector tokenizeWhereClause(const std::string& clause);
bool parsePredicate(const Vector& tokens, size_t& position, QueryPredicate& predicate);

ExpressionNode* parseWhereExpression(const std::string& where_clause);


bool evaluatePredicate(const QueryPredicate& predicate, const HashMap<std::string>& context);
bool evaluateExpression(ExpressionNode* node, const HashMap<std::string>& context);

void executeInsertCommand(const std::string& command, DatabaseSchema& schema);
void executeDeleteCommand(const std::string& command, DatabaseSchema& schema);
void executeSelectCommand(const std::string& command, DatabaseSchema& schema);

void executeCommand(const std::string& command, DatabaseSchema& schema);

std::string readCompleteCommand(std::istream& input);

#endif