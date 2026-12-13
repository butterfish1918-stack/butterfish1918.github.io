#pragma once
namespace orion {
enum class SaveTarget {ChooseFolder,ReuseFolder,UnavailableFolder};
constexpr SaveTarget folderSaveTarget(bool forceChoose,bool hasConfirmedFolder,bool folderAvailable) noexcept{
 if(forceChoose||!hasConfirmedFolder)return SaveTarget::ChooseFolder;
 return folderAvailable?SaveTarget::ReuseFolder:SaveTarget::UnavailableFolder;
}
}
