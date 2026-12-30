/*
  ==============================================================================

    TomBoy - Presets/PresetManager.h
    External XML Preset Manager matching Haba the Jut studio plugin conventions.

    Storage location (XDG-compliant via JUCE userApplicationDataDirectory):
      Linux:   ~/.config/Haba the Jut/TomBoy/Presets/
      macOS:   ~/Library/Application Support/Haba the Jut/TomBoy/Presets/
      Windows: %APPDATA%\Haba the Jut\TomBoy\Presets\

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "../TomVoice.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <map>
#include <mutex>
#include <vector>

namespace tomboy
{

constexpr int kNumToms = 4;

struct FactoryPreset
{
    const char* category;
    const char* name;
    std::array<TomParams, kNumToms> toms; // 0: High, 1: Mid, 2: Low, 3: Floor
    float masterPunch;                    // 0..1
    float masterDrive;                    // 0..1
    float masterHumanize;                 // 0..1
    float masterLevelDb;                  // -24..+6 dB
};

class PresetManager
{
public:
    static constexpr const char* kXmlRootTag  = "TomBoyPreset";
    static constexpr const char* kPluginTitle = "TomBoy";
    static constexpr const char* kCompanyDir  = "Haba the Jut";
    static constexpr const char* kPluginDir   = "TomBoy";
    static constexpr const char* kPresetsDir  = "Presets";
    static constexpr int kFormatVersion       = 1;

    struct PresetEntry
    {
        juce::File file;
        juce::String name;         // Filename without ".xml"
        juce::String relativePath; // e.g. "Analog & Vintage/808 Classic"
    };

    struct FolderNode
    {
        juce::String name;
        std::vector<FolderNode> subFolders;
        std::vector<int> presetIndices;
    };

    static juce::File getPluginDataDirectory()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
            .getChildFile (kCompanyDir)
            .getChildFile (kPluginDir);
    }

    static juce::File getPresetsRootDirectory()
    {
        return getPluginDataDirectory().getChildFile (kPresetsDir);
    }

    static juce::File getUserPresetsDirectory()
    {
        return getPresetsRootDirectory().getChildFile ("User");
    }

    static const std::vector<FactoryPreset>& getFactoryPresets()
    {
        static const std::vector<FactoryPreset> presets = {
            // =================================================================
            // 1. Analog & Vintage (4)
            // =================================================================
            {
                "Analog & Vintage", "808 Classic",
                {{
                    // tuneHz, sweep, decayMs, shell, snap, noise, pan, level
                    { 220.0f, 0.34f, 280.0f, 0.05f, 0.14f, 0.02f, -0.35f, 0.84f },
                    { 165.0f, 0.36f, 340.0f, 0.05f, 0.12f, 0.02f, -0.10f, 0.85f },
                    { 118.0f, 0.40f, 420.0f, 0.04f, 0.10f, 0.02f,  0.15f, 0.86f },
                    {  82.0f, 0.44f, 540.0f, 0.04f, 0.08f, 0.01f,  0.38f, 0.88f }
                }},
                0.22f, 0.12f, 0.10f, 0.0f
            },
            {
                "Analog & Vintage", "909 Punch",
                {{
                    { 245.0f, 0.52f, 230.0f, 0.22f, 0.46f, 0.16f, -0.38f, 0.84f },
                    { 182.0f, 0.54f, 280.0f, 0.20f, 0.44f, 0.14f, -0.12f, 0.85f },
                    { 130.0f, 0.56f, 340.0f, 0.18f, 0.42f, 0.12f,  0.14f, 0.86f },
                    {  92.0f, 0.58f, 420.0f, 0.16f, 0.38f, 0.10f,  0.38f, 0.88f }
                }},
                0.48f, 0.24f, 0.18f, 0.0f
            },
            {
                "Analog & Vintage", "Simmons SDS-V",
                {{
                    { 230.0f, 0.78f, 260.0f, 0.14f, 0.55f, 0.48f, -0.45f, 0.82f },
                    { 170.0f, 0.80f, 310.0f, 0.14f, 0.52f, 0.45f, -0.15f, 0.84f },
                    { 122.0f, 0.82f, 370.0f, 0.12f, 0.48f, 0.42f,  0.15f, 0.85f },
                    {  86.0f, 0.85f, 440.0f, 0.12f, 0.45f, 0.38f,  0.45f, 0.86f }
                }},
                0.55f, 0.32f, 0.20f, -0.5f
            },
            {
                "Analog & Vintage", "Lo-Fi Tape",
                {{
                    { 195.0f, 0.38f, 190.0f, 0.26f, 0.24f, 0.22f, -0.30f, 0.82f },
                    { 148.0f, 0.40f, 230.0f, 0.24f, 0.22f, 0.20f, -0.10f, 0.84f },
                    { 108.0f, 0.42f, 280.0f, 0.22f, 0.20f, 0.18f,  0.10f, 0.86f },
                    {  76.0f, 0.44f, 340.0f, 0.20f, 0.18f, 0.16f,  0.30f, 0.88f }
                }},
                0.30f, 0.48f, 0.32f, -0.5f
            },

            // =================================================================
            // 2. Acoustic & Tribal (4)
            // =================================================================
            {
                "Acoustic & Tribal", "Acoustic Kit",
                {{
                    { 210.0f, 0.26f, 360.0f, 0.42f, 0.52f, 0.18f, -0.42f, 0.82f },
                    { 156.0f, 0.28f, 440.0f, 0.40f, 0.48f, 0.16f, -0.14f, 0.84f },
                    { 114.0f, 0.30f, 540.0f, 0.38f, 0.45f, 0.14f,  0.16f, 0.85f },
                    {  80.0f, 0.32f, 680.0f, 0.36f, 0.42f, 0.12f,  0.44f, 0.88f }
                }},
                0.35f, 0.14f, 0.42f, 0.0f
            },
            {
                "Acoustic & Tribal", "Melodic Tribal",
                {{
                    { 261.6f, 0.22f, 520.0f, 0.32f, 0.34f, 0.08f, -0.36f, 0.84f },
                    { 196.0f, 0.22f, 600.0f, 0.30f, 0.32f, 0.08f, -0.12f, 0.85f },
                    { 146.8f, 0.24f, 690.0f, 0.28f, 0.30f, 0.07f,  0.12f, 0.86f },
                    { 110.0f, 0.25f, 820.0f, 0.26f, 0.28f, 0.06f,  0.36f, 0.88f }
                }},
                0.25f, 0.16f, 0.38f, 0.0f
            },
            {
                "Acoustic & Tribal", "Jazz Bop",
                {{
                    { 295.0f, 0.18f, 420.0f, 0.48f, 0.44f, 0.12f, -0.36f, 0.80f },
                    { 225.0f, 0.20f, 480.0f, 0.46f, 0.40f, 0.10f, -0.12f, 0.82f },
                    { 168.0f, 0.22f, 560.0f, 0.44f, 0.38f, 0.10f,  0.14f, 0.84f },
                    { 120.0f, 0.24f, 660.0f, 0.42f, 0.35f, 0.09f,  0.38f, 0.86f }
                }},
                0.20f, 0.08f, 0.46f, 0.0f
            },
            {
                "Acoustic & Tribal", "Concert Timpani",
                {{
                    { 174.6f, 0.14f, 920.0f,  0.36f, 0.24f, 0.06f, -0.38f, 0.84f },
                    { 130.8f, 0.15f, 1100.0f, 0.34f, 0.22f, 0.06f, -0.12f, 0.85f },
                    {  98.0f, 0.16f, 1280.0f, 0.32f, 0.20f, 0.05f,  0.14f, 0.86f },
                    {  73.4f, 0.18f, 1480.0f, 0.30f, 0.18f, 0.05f,  0.38f, 0.88f }
                }},
                0.18f, 0.10f, 0.35f, 0.0f
            },

            // =================================================================
            // 3. Electronic & Heavy (4)
            // =================================================================
            {
                "Electronic & Heavy", "Techno Rumble",
                {{
                    { 168.0f, 0.62f, 200.0f, 0.28f, 0.40f, 0.14f, -0.25f, 0.82f },
                    { 126.0f, 0.66f, 250.0f, 0.26f, 0.38f, 0.12f, -0.08f, 0.85f },
                    {  94.0f, 0.72f, 330.0f, 0.24f, 0.35f, 0.10f,  0.08f, 0.88f },
                    {  62.0f, 0.78f, 480.0f, 0.20f, 0.32f, 0.08f,  0.22f, 0.92f }
                }},
                0.62f, 0.54f, 0.12f, -1.0f
            },
            {
                "Electronic & Heavy", "Industrial Metal",
                {{
                    { 275.0f, 0.48f, 420.0f, 0.82f, 0.72f, 0.34f, -0.45f, 0.80f },
                    { 198.0f, 0.52f, 520.0f, 0.80f, 0.68f, 0.30f, -0.15f, 0.82f },
                    { 138.0f, 0.56f, 640.0f, 0.76f, 0.64f, 0.28f,  0.15f, 0.84f },
                    {  90.0f, 0.60f, 780.0f, 0.72f, 0.60f, 0.24f,  0.45f, 0.86f }
                }},
                0.65f, 0.68f, 0.25f, -1.5f
            },
            {
                "Electronic & Heavy", "Electro Zap",
                {{
                    { 310.0f, 0.92f, 180.0f, 0.18f, 0.62f, 0.24f, -0.48f, 0.82f },
                    { 225.0f, 0.94f, 220.0f, 0.16f, 0.58f, 0.22f, -0.16f, 0.84f },
                    { 158.0f, 0.96f, 260.0f, 0.14f, 0.54f, 0.20f,  0.16f, 0.85f },
                    { 102.0f, 0.98f, 320.0f, 0.12f, 0.50f, 0.18f,  0.48f, 0.86f }
                }},
                0.58f, 0.36f, 0.08f, -0.5f
            },
            {
                "Electronic & Heavy", "Sub Floor",
                {{
                    { 135.0f, 0.45f, 340.0f, 0.10f, 0.26f, 0.06f, -0.20f, 0.84f },
                    {  98.0f, 0.48f, 420.0f, 0.08f, 0.24f, 0.05f, -0.06f, 0.86f },
                    {  72.0f, 0.52f, 540.0f, 0.06f, 0.20f, 0.04f,  0.06f, 0.88f },
                    {  50.0f, 0.58f, 720.0f, 0.05f, 0.18f, 0.03f,  0.16f, 0.92f }
                }},
                0.44f, 0.38f, 0.14f, -0.5f
            }
        };

        return presets;
    }

    static const std::vector<juce::String>& getAllPresetParamIds()
    {
        static const std::vector<juce::String> ids = []
        {
            std::vector<juce::String> list;
            static constexpr const char* suffixes[] = { "tune", "sweep", "decay", "shell", "snap", "noise", "pan", "level" };
            for (int t = 0; t < kNumToms; ++t)
                for (const char* s : suffixes)
                    list.push_back ("tom" + juce::String (t) + "_" + s);

            list.push_back ("master_punch");
            list.push_back ("master_drive");
            list.push_back ("master_humanize");
            list.push_back ("master_level");
            return list;
        }();
        return ids;
    }

    void initialize()
    {
        std::lock_guard<std::mutex> lock (mutex_);
        const auto rootDir = getPresetsRootDirectory();
        rootDir.createDirectory();
        getUserPresetsDirectory().createDirectory();

        writeMissingFactoryPresetsLocked();
        rescanLocked();

        if (! presets_.empty())
        {
            int defIdx = findIndexByRelativePathLocked ("Analog & Vintage/808 Classic");
            if (defIdx < 0)
                defIdx = 0;
            currentIndex_ = defIdx;
            currentRelativePath_ = presets_[static_cast<size_t> (defIdx)].relativePath;
        }
        changeGeneration_.fetch_add (1u, std::memory_order_release);
    }

    /** Restores all factory XML presets without touching user files or folders. */
    void restoreFactoryPresets()
    {
        std::lock_guard<std::mutex> lock (mutex_);
        getPresetsRootDirectory().createDirectory();
        getUserPresetsDirectory().createDirectory();
        writeFactoryPresetsLocked (true);
        rescanLocked();
        changeGeneration_.fetch_add (1u, std::memory_order_release);
    }

    void rescan()
    {
        std::lock_guard<std::mutex> lock (mutex_);
        rescanLocked();
        changeGeneration_.fetch_add (1u, std::memory_order_release);
    }

    uint32_t getChangeGeneration() const noexcept
    {
        return changeGeneration_.load (std::memory_order_acquire);
    }

    int getNumPresets() const
    {
        std::lock_guard<std::mutex> lock (mutex_);
        return static_cast<int> (presets_.size());
    }

    int getCurrentPresetIndex() const
    {
        std::lock_guard<std::mutex> lock (mutex_);
        return currentIndex_;
    }

    juce::String getCurrentPresetName() const
    {
        std::lock_guard<std::mutex> lock (mutex_);
        if (currentIndex_ >= 0 && currentIndex_ < static_cast<int> (presets_.size()))
            return presets_[static_cast<size_t> (currentIndex_)].name;
        if (currentRelativePath_.isNotEmpty())
            return currentRelativePath_.fromLastOccurrenceOf ("/", false, false);
        return "Init";
    }

    juce::String getCurrentPresetRelativePath() const
    {
        std::lock_guard<std::mutex> lock (mutex_);
        return currentRelativePath_;
    }

    juce::String getPresetDisplayPath (int index) const
    {
        std::lock_guard<std::mutex> lock (mutex_);
        if (index < 0 || index >= static_cast<int> (presets_.size()))
            return "Init";
        return presets_[static_cast<size_t> (index)].relativePath.replace ("/", " / ");
    }

    void setCurrentPresetByRelativePath (const juce::String& relPath, int fallbackIndex = 0)
    {
        std::lock_guard<std::mutex> lock (mutex_);
        if (relPath.isNotEmpty())
        {
            const int found = findIndexByRelativePathLocked (relPath);
            if (found >= 0)
            {
                currentIndex_ = found;
                currentRelativePath_ = presets_[static_cast<size_t> (found)].relativePath;
                changeGeneration_.fetch_add (1u, std::memory_order_release);
                return;
            }
            currentIndex_ = -1;
            currentRelativePath_ = relPath;
            changeGeneration_.fetch_add (1u, std::memory_order_release);
            return;
        }

        if (! presets_.empty())
        {
            const int clamped = std::clamp (fallbackIndex, 0, static_cast<int> (presets_.size()) - 1);
            currentIndex_ = clamped;
            currentRelativePath_ = presets_[static_cast<size_t> (clamped)].relativePath;
            changeGeneration_.fetch_add (1u, std::memory_order_release);
        }
    }

    bool loadPresetByIndex (juce::AudioProcessorValueTreeState& apvts, int index)
    {
        juce::File file;
        {
            std::lock_guard<std::mutex> lock (mutex_);
            if (presets_.empty())
                return false;
            const int clamped = std::clamp (index, 0, static_cast<int> (presets_.size()) - 1);
            file = presets_[static_cast<size_t> (clamped)].file;
            currentIndex_ = clamped;
            currentRelativePath_ = presets_[static_cast<size_t> (clamped)].relativePath;
        }
        return loadPresetFromFile (apvts, file);
    }

    bool loadPresetFromFile (juce::AudioProcessorValueTreeState& apvts, const juce::File& file)
    {
        auto xml = juce::XmlDocument::parse (file);
        if (xml == nullptr || ! xml->hasTagName (kXmlRootTag))
            return false;

        std::map<juce::String, float> loadedValues;
        for (auto* child : xml->getChildWithTagNameIterator ("PARAM"))
        {
            const auto id = child->getStringAttribute ("id");
            if (id.isNotEmpty() && child->hasAttribute ("value"))
                loadedValues[id] = static_cast<float> (child->getDoubleAttribute ("value"));
        }

        for (const auto& paramID : getAllPresetParamIds())
        {
            auto* param = apvts.getParameter (paramID);
            if (param == nullptr)
                continue;

            const auto it = loadedValues.find (paramID);
            if (it != loadedValues.end())
                param->setValueNotifyingHost (param->convertTo0to1 (it->second));
            else
                param->setValueNotifyingHost (param->getDefaultValue());
        }

        {
            std::lock_guard<std::mutex> lock (mutex_);
            const int idx = findIndexByFileLocked (file);
            if (idx >= 0)
            {
                currentIndex_ = idx;
                currentRelativePath_ = presets_[static_cast<size_t> (idx)].relativePath;
            }
            else
            {
                currentIndex_ = -1;
                currentRelativePath_ = makeRelativePath (file);
            }
            changeGeneration_.fetch_add (1u, std::memory_order_release);
        }
        return true;
    }

    bool savePresetToFile (const juce::AudioProcessorValueTreeState& apvts, const juce::File& targetFile)
    {
        auto file = targetFile;
        if (! file.hasFileExtension (".xml"))
            file = file.withFileExtension (".xml");

        file.getParentDirectory().createDirectory();

        auto xml = std::make_unique<juce::XmlElement> (kXmlRootTag);
        xml->setAttribute ("formatVersion", kFormatVersion);
        xml->setAttribute ("plugin", kPluginTitle);

        for (const auto& paramID : getAllPresetParamIds())
        {
            if (auto* rawPtr = apvts.getRawParameterValue (paramID))
            {
                const float rawVal = rawPtr->load (std::memory_order_relaxed);
                auto* pElem = xml->createNewChildElement ("PARAM");
                pElem->setAttribute ("id", paramID);
                pElem->setAttribute ("value", formatFloat (rawVal));
            }
        }

        if (! xml->writeTo (file))
            return false;

        std::lock_guard<std::mutex> lock (mutex_);
        rescanLocked();
        const int idx = findIndexByFileLocked (file);
        if (idx >= 0)
        {
            currentIndex_ = idx;
            currentRelativePath_ = presets_[static_cast<size_t> (idx)].relativePath;
        }
        else
        {
            currentIndex_ = -1;
            currentRelativePath_ = file.getFileNameWithoutExtension();
        }
        changeGeneration_.fetch_add (1u, std::memory_order_release);
        return true;
    }

    void populatePopupMenu (juce::PopupMenu& menu, int presetIdBase = 100) const
    {
        std::lock_guard<std::mutex> lock (mutex_);
        populateMenuRecursive (menu, rootNode_, presetIdBase);
    }

    juce::File getSuggestedSaveDirectory() const
    {
        const auto userDir = getUserPresetsDirectory();
        userDir.createDirectory();

        std::lock_guard<std::mutex> lock (mutex_);
        if (currentIndex_ >= 0 && currentIndex_ < static_cast<int> (presets_.size()))
        {
            const auto parent = presets_[static_cast<size_t> (currentIndex_)].file.getParentDirectory();
            if (parent.isDirectory() && ! isFactoryCategoryName (parent.getFileName()))
                return parent;
        }
        return userDir;
    }

private:
    static bool isFactoryCategoryName (const juce::String& folderName)
    {
        for (const auto& fp : getFactoryPresets())
        {
            if (folderName.equalsIgnoreCase (fp.category))
                return true;
        }
        return folderName.equalsIgnoreCase ("Factory");
    }

    static juce::String formatFloat (float v)
    {
        if (std::abs (v - std::round (v)) < 1.0e-4f)
            return juce::String (v, 1);
        return juce::String (v, 3).trimCharactersAtEnd ("0");
    }

    static juce::String makeRelativePath (const juce::File& file)
    {
        const auto root = getPresetsRootDirectory();
        if (file.isAChildOf (root))
        {
            auto rel = file.getRelativePathFrom (root).replaceCharacter ('\\', '/');
            if (rel.endsWithIgnoreCase (".xml"))
                rel = rel.dropLastCharacters (4);
            return rel;
        }
        return file.getFileNameWithoutExtension();
    }

    static bool isValidPresetXmlFile (const juce::File& file)
    {
        if (! file.existsAsFile() || ! file.hasFileExtension (".xml"))
            return false;

        juce::FileInputStream in (file);
        if (! in.openedOk())
            return false;

        char header[256] {};
        const int bytesRead = in.read (header, static_cast<int> (sizeof (header) - 1));
        if (bytesRead <= 0)
            return false;

        return juce::String::fromUTF8 (header, bytesRead).contains (kXmlRootTag);
    }

    static std::unique_ptr<juce::XmlElement> buildXmlFromFactoryPreset (const FactoryPreset& p)
    {
        auto xml = std::make_unique<juce::XmlElement> (kXmlRootTag);
        xml->setAttribute ("formatVersion", kFormatVersion);
        xml->setAttribute ("plugin", kPluginTitle);

        auto addParam = [&xml] (const juce::String& id, float val)
        {
            auto* e = xml->createNewChildElement ("PARAM");
            e->setAttribute ("id", id);
            e->setAttribute ("value", formatFloat (val));
        };

        for (int t = 0; t < kNumToms; ++t)
        {
            const auto& tp = p.toms[static_cast<size_t> (t)];
            const juce::String prefix = "tom" + juce::String (t) + "_";
            addParam (prefix + "tune",  tp.tuneHz);
            addParam (prefix + "sweep", tp.sweep);
            addParam (prefix + "decay", tp.decayMs);
            addParam (prefix + "shell", tp.shell);
            addParam (prefix + "snap",  tp.snap);
            addParam (prefix + "noise", tp.noise);
            addParam (prefix + "pan",   tp.pan);
            addParam (prefix + "level", tp.level);
        }

        addParam ("master_punch",    p.masterPunch);
        addParam ("master_drive",    p.masterDrive);
        addParam ("master_humanize", p.masterHumanize);
        addParam ("master_level",    p.masterLevelDb);

        return xml;
    }

    void writeMissingFactoryPresetsLocked()
    {
        writeFactoryPresetsLocked (false);
    }

    void writeFactoryPresetsLocked (bool overwriteExisting)
    {
        const auto root = getPresetsRootDirectory();
        for (const auto& fp : getFactoryPresets())
        {
            const auto catDir = (fp.category != nullptr && fp.category[0] != '\0')
                              ? root.getChildFile (fp.category)
                              : root;
            catDir.createDirectory();
            const auto file = catDir.getChildFile (juce::String (fp.name) + ".xml");
            if (! overwriteExisting && file.existsAsFile())
                continue;
            if (auto xml = buildXmlFromFactoryPreset (fp))
                xml->writeTo (file);
        }
    }

    void rescanLocked()
    {
        const juce::String prevRelPath = currentRelativePath_;

        presets_.clear();
        rootNode_ = FolderNode {};
        rootNode_.name = kPresetsDir;

        const auto root = getPresetsRootDirectory();
        if (root.isDirectory())
            scanDirectoryRecursiveLocked (root, rootNode_, 0);

        if (prevRelPath.isNotEmpty())
            currentIndex_ = findIndexByRelativePathLocked (prevRelPath);
        else
            currentIndex_ = presets_.empty() ? -1 : 0;
    }

    void scanDirectoryRecursiveLocked (const juce::File& dir, FolderNode& node, int depth)
    {
        if (depth > 8)
            return;

        auto childDirs = dir.findChildFiles (juce::File::findDirectories, false);
        std::sort (childDirs.begin(), childDirs.end(),
                   [] (const juce::File& a, const juce::File& b)
                   {
                       return a.getFileName().compareNatural (b.getFileName()) < 0;
                   });

        for (const auto& subDir : childDirs)
        {
            if (subDir.isSymbolicLink() || subDir.getFileName().startsWithChar ('.'))
                continue;

            FolderNode subNode;
            subNode.name = subDir.getFileName();
            scanDirectoryRecursiveLocked (subDir, subNode, depth + 1);

            if (! subNode.presetIndices.empty() || ! subNode.subFolders.empty())
                node.subFolders.push_back (std::move (subNode));
        }

        auto childFiles = dir.findChildFiles (juce::File::findFiles, false, "*.xml");
        std::sort (childFiles.begin(), childFiles.end(),
                   [] (const juce::File& a, const juce::File& b)
                   {
                       return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0;
                   });

        for (const auto& f : childFiles)
        {
            if (! isValidPresetXmlFile (f))
                continue;

            const int idx = static_cast<int> (presets_.size());
            PresetEntry entry;
            entry.file = f;
            entry.name = f.getFileNameWithoutExtension();
            entry.relativePath = makeRelativePath (f);
            presets_.push_back (std::move (entry));
            node.presetIndices.push_back (idx);
        }
    }

    void populateMenuRecursive (juce::PopupMenu& menu, const FolderNode& node, int presetIdBase) const
    {
        for (const auto& sub : node.subFolders)
        {
            juce::PopupMenu subMenu;
            populateMenuRecursive (subMenu, sub, presetIdBase);
            menu.addSubMenu (sub.name, subMenu);
        }

        if (! node.subFolders.empty() && ! node.presetIndices.empty())
            menu.addSeparator();

        for (int idx : node.presetIndices)
        {
            const bool isCurrent = (idx == currentIndex_);
            menu.addItem (presetIdBase + idx,
                          presets_[static_cast<size_t> (idx)].name,
                          true,
                          isCurrent);
        }
    }

    int findIndexByRelativePathLocked (const juce::String& relPath) const
    {
        for (size_t i = 0; i < presets_.size(); ++i)
        {
            if (presets_[i].relativePath.equalsIgnoreCase (relPath))
                return static_cast<int> (i);
        }
        return -1;
    }

    int findIndexByFileLocked (const juce::File& file) const
    {
        for (size_t i = 0; i < presets_.size(); ++i)
        {
            if (presets_[i].file == file)
                return static_cast<int> (i);
        }
        return -1;
    }

    mutable std::mutex mutex_;
    std::vector<PresetEntry> presets_;
    FolderNode rootNode_;
    int currentIndex_ = -1;
    juce::String currentRelativePath_;
    std::atomic<uint32_t> changeGeneration_ { 0 };
};

} // namespace tomboy
