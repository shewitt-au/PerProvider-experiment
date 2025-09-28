// PerProvider.cpp
//

using namespace std;

class Manager;
class Member;

struct DLinkedListNode
{
    Member *m_pPrev = nullptr;
    Member *m_pNext = nullptr;
};

class Member : public DLinkedListNode
{
public:
    Member(Manager& mgr, const char* name);

private:
    const char* m_name;
};

class Manager
{
public:
    void addMember(Member* pMember);
    DLinkedListNode m_fakeHead;
    Member* m_pTail = static_cast<Member*>(&m_fakeHead);
};

void Manager::addMember(Member* pMember)
{
    m_pTail->m_pNext = pMember;
    pMember->m_pPrev = m_pTail;
    m_pTail = pMember;
}

Member::Member(Manager &mgr, const char* name) : m_name(name)
{
    mgr.addMember(this);
}

class Test
{
public:
    Manager m_mgr;
    Member a{ m_mgr, "a" };
    Member b{ m_mgr, "b" };
};

int main()
{
    Test t;

    return 0;
}
