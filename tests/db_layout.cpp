// Sizes of the database classes as the port's own headers see them.
#include "Database/Connection.h"
#include "Database/Results.h"

extern const size_t port_connection_size = sizeof(Database::Connection);
extern const size_t port_results_size = sizeof(Database::Results);
