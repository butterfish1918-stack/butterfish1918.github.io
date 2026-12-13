#pragma once
#include <array>
namespace orion {
constexpr std::array<int,10> chainSlotIds{{1,10,11,12,6,7,8,9,2,3}};
inline bool chainSlotInstrument(int i) noexcept{return i>=0&&i<4;}
inline bool sessionSaveHold(bool writing,bool awaitingComposition,bool transitionPending) noexcept{return writing||awaitingComposition||transitionPending;}
enum class TransitionChoice {Cancel,Save,Discard};
inline TransitionChoice transitionChoice(int result,bool integrated) noexcept{
 if(integrated)return result==1?TransitionChoice::Save:result==2?TransitionChoice::Discard:TransitionChoice::Cancel;
 return result==1?TransitionChoice::Discard:TransitionChoice::Cancel;
}
inline bool mayContinueAfterSave(bool success,bool activeWork,bool tokenMatches) noexcept{return success&&!activeWork&&tokenMatches;}
}
