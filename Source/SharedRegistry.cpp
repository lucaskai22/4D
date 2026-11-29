#include "SharedRegistry.h"
#include <cstdlib>
#include <vector>

namespace space
{
namespace
{
    struct Header { char reserved[64]; };
    constexpr size_t totalBytes = sizeof (Header) + sizeof (Slot) * (size_t) SharedRegistry::maxSlots;
}

SharedRegistry& SharedRegistry::get()
{
    static SharedRegistry instance;
    return instance;
}

SharedRegistry::SharedRegistry()
{
    // The file name carries the layout version: if Slot ever changes, bump it.
    const auto dir  = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("3DSPACE");
    const auto file = dir.getChildFile ("registry_v1.bin");

    void* base = nullptr;

    if (dir.createDirectory().wasOk())
    {
        juce::InterProcessLock lock ("3DSPACE_registry_init");

        if (lock.enter (2000))
        {
            if (file.getSize() != (juce::int64) totalBytes)
            {
                file.deleteFile();

                juce::FileOutputStream out (file);
                if (out.openedOk())
                {
                    std::vector<char> zeros (totalBytes, 0);
                    out.write (zeros.data(), zeros.size());
                    out.flush();
                }
            }
            lock.exit();
        }

        mapped = std::make_unique<juce::MemoryMappedFile> (file, juce::MemoryMappedFile::readWrite, false);

        if (mapped->getData() != nullptr && mapped->getSize() >= totalBytes)
            base = mapped->getData();
        else
            mapped.reset();
    }

    if (base == nullptr)
    {
        // Still fully functional between instances living in the same process.
        fallbackMemory = std::calloc (1, totalBytes);
        base = fallbackMemory;
    }

    slots = reinterpret_cast<Slot*> (static_cast<char*> (base) + sizeof (Header));
}

SharedRegistry::~SharedRegistry()
{
    mapped.reset();
    std::free (fallbackMemory);
}

Slot* SharedRegistry::claim (uint64_t id)
{
    const auto now = juce::Time::currentTimeMillis();

    // already ours?
    for (int i = 0; i < maxSlots; ++i)
        if (slots[i].owner.load() == id)
        {
            slots[i].heartbeat.store (now);
            return &slots[i];
        }

    for (int i = 0; i < maxSlots; ++i)
    {
        Slot& s = slots[i];
        uint64_t current = s.owner.load();
        const bool free = current == 0 || (now - s.heartbeat.load()) >= staleMs;

        if (! free)
            continue;

        if (s.owner.compare_exchange_strong (current, id))
        {
            s.heartbeat.store (now);
            s.peakL.store (0.0f);  s.peakR.store (0.0f);  s.rms.store (0.0f);
            s.name[0] = 0;
            return &s;
        }
    }

    return nullptr; // registry full
}

void SharedRegistry::release (Slot* slot, uint64_t id) noexcept
{
    if (slot == nullptr)
        return;

    uint64_t expected = id;
    slot->owner.compare_exchange_strong (expected, 0);
}

} // namespace space
