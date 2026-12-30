// The plural rules a language picks by number. Forms count from 1.
#include "Localization/Language.h"

namespace Localization {

namespace {

bool InRange(int iNumber, int iFirst, int iLast) { return iNumber >= iFirst && iNumber <= iLast; }

int Rule1(int) { return 1; }
int Rule2(int n) { return n != 1 ? 2 : 1; }
int Rule3(int n) { return n == 0 || n == 1 ? 1 : 2; }
int Rule4(int n) { return n == 0 ? 1 : n % 10 == 1 && n != 11 ? 2 : 3; }
int Rule5(int n) { return n == 1 ? 1 : n == 2 ? 2 : 3; }
int Rule6(int n) { return n == 1 ? 1 : n == 0 || n % 100 <= 19 ? 2 : 3; }
int Rule7(int n) { return n % 10 == 1 ? 1 : n % 10 == 0 ? 2 : 3; }
int Rule8(int n) { return n % 10 == 1 && n != 11 ? 1 : InRange(n % 10, 2, 4) && !InRange(n, 12, 14) ? 2 : 3; }
int Rule9(int n) { return n == 1 ? 1 : InRange(n, 2, 4) ? 2 : 3; }
int Rule10(int n) { return n == 1 ? 1 : InRange(n % 10, 2, 4) && !InRange(n, 12, 14) ? 2 : 3; }
int Rule11(int n) { return n % 10 == 1 ? 1 : n % 10 == 2 ? 2 : InRange(n % 10, 3, 4) ? 3 : 4; }
int Rule12(int n) { return InRange(n, 1, 2) ? n : InRange(n, 3, 6) ? 3 : InRange(n, 7, 10) ? 4 : 5; }
int Rule13(int n)
{
    return InRange(n, 1, 2) ? n : InRange(n % 100, 3, 10) ? 3 : InRange(n % 100, 11, 99) ? 4 : n != 0 ? 5 : 6;
}
int Rule14(int n) { return n == 1 ? 1 : n == 0 || n % 100 <= 10 ? 2 : InRange(n % 100, 11, 19) ? 3 : 4; }
int Rule15(int n) { return InRange(n % 10, 1, 2) ? n % 10 : 3; }
int Rule16(int n) { return n % 10 == 1 && n != 11 ? 1 : 2; }

const struct Rule {
    unsigned int m_uiForms;
    int (*m_pkForm)(int);
} kRules[] = {
    {1, Rule1}, {2, Rule2}, {2, Rule3}, {3, Rule4}, {3, Rule5}, {3, Rule6}, {3, Rule7}, {3, Rule8},
    {3, Rule9}, {3, Rule10}, {4, Rule11}, {5, Rule12}, {6, Rule13}, {4, Rule14}, {3, Rule15}, {2, Rule16},
};

class PluralityRule : public IPluralityRule {
public:
    PluralityRule(const Rule& kRule) : m_kRule(kRule) {}
    unsigned int GetMaxPluralForms() const override { return m_kRule.m_uiForms; }
    unsigned int GetPluralForm(int iNumber) const override { return m_kRule.m_pkForm(iNumber); }

private:
    const Rule& m_kRule;
};

}  // namespace

IPluralityRule* CreatePluralityRule(int iRule)
{
    if (iRule < 1 || (size_t)iRule > std::size(kRules))
        return 0;
    return new PluralityRule(kRules[iRule - 1]);
}

}  // namespace Localization
