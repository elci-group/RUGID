#pragma once
// Opt-in rendering of potential seasonal appearance. Does not create canonical
// leaves, alter saved state, or infer historical biological birth time.
namespace SpringAppearance {
 static constexpr uint32_t nominalExpansionHours=21u*24u, initialScaleQ=36044; // illustrative 55% to full linear span
 inline uint32_t firstOpenDay(uint32_t threshold) {
  if(threshold>=T::Q)return UINT32_MAX;
  // Smallest day d satisfying floor(d*Q/30) > threshold in the existing healthy ramp.
  return uint32_t((uint64_t(threshold+1)*30+T::Q-1)/T::Q);
 }
 inline uint16_t potentialSizeQ(const T::State&t,uint64_t leafID) {
  auto threshold=uint32_t(T::mix(t.seed^leafID)&65535);
  auto first=firstOpenDay(threshold);
  if(first==UINT32_MAX)return T::Q; // excluded by canonical living rule
  uint32_t hour=t.tick%T::HOURS_PER_YEAR;
  uint32_t start=(uint32_t(T::preset(t.species).bud_day)+first)*24;
  uint32_t elapsed=hour>start?hour-start:0;
  if(elapsed>=nominalExpansionHours)return T::Q;
  return uint16_t(initialScaleQ+uint64_t(T::Q-initialScaleQ)*elapsed/nominalExpansionHours);
 }
}
