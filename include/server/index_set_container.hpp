#ifndef INDEX_SET_CONTAINER_HPP
#define INDEX_SET_CONTAINER_HPP

#include <unordered_set>
#include <mutex>

class IndexSetContainer final
{
private:
	std::mutex mutex;
	std::unordered_set<uint64_t> clientIndexSet;
public:
	bool contains(uint64_t id);
	void insert(uint64_t id);
	void erase(uint64_t id);
};

#endif