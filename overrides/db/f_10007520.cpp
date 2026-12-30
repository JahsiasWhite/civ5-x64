// Inline in the original; the gameplay DLL needs it to exist on its own.
#include "Database/Connection.h"
#include "Database/Results.h"

namespace Database {

Results::~Results()
{
    if (m_Command.stmt != 0)
        FinalizeCommand_10002ce0(&m_Command);
    if (m_szColumns != 0)
        Free_1000ecc0((void*)m_szColumns);
    m_szColumns = 0;
}

}
