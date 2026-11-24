#include <mishmesh/sound/ToneOutput.h>

namespace mishmesh { namespace sound {

// For boards whose speaker sits behind a codec mishmesh does not drive yet: the
// engine sequences as usual and every note is dropped here.
class ToneOutputNull : public IToneOutput {
public:
  void begin() override {}
  void tone(uint16_t, VolumeLevel) override {}
  void silence() override {}
};

static ToneOutputNull s_out;
IToneOutput* defaultToneOutput() { return &s_out; }

}}  // namespace mishmesh::sound
