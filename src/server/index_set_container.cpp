#include "server/index_set_container.hpp"

bool IndexSetContainer::contains(uint64_t id)
{
	std::lock_guard<std::mutex> lock(mutex);
	return clientIndexSet.contains(id);
}
void IndexSetContainer::insert(uint64_t id)
{
	std::lock_guard<std::mutex> lock(mutex);
	clientIndexSet.insert(id);
}
void IndexSetContainer::erase(uint64_t id)
{
	std::lock_guard<std::mutex> lock(mutex);
	clientIndexSet.erase(id);
}