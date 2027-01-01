// 소리의 바깥쪽: 압축된 소리 풀기, 배경 음악 흘려 틀기, 스피커로 내보내기
#pragma once
#include <atomic>
#include "../ui/base.hpp"

namespace Synth {
constexpr int SR = 48000, BLOCK = 128; // 1초의 표본 수, 한 번에 만드는 표본 수
struct Clip { vector<float> d[2]; vector<int16_t> s; };
} // namespace Synth

namespace Audio {
/** m4a 하나를 통째로 푼다. small 이면 작게(16비트, 한 줄) 담는다. 못 풀면 빈 것 */
std::shared_ptr<Synth::Clip> decode(const vector<u8> &file, bool small = false);

/** 흘려 트는 곡. 되풀이하고, 부르지 않으면 서서히 작아졌다가 그 자리에서 멈춘다 */
struct Song {
  explicit Song(vector<u8> file);
  ~Song();
  bool feed();                                  // 앞으로 2초를 채워 둔다 (푸는 실)
  void mix(float *out, int n, float want);      // 더해 넣는다 (소리 실)
  bool busy() const;
private:
  struct Own;
  std::unique_ptr<Own> own;
};

extern bool deaf; // 시험용: 스피커에 내지 않고 시간만 맞춘다
extern std::atomic<bool> held; // 시험용: 소리의 실을 세워 두고 시험이 손으로 길어 올린다
extern void (*tap)(const float *d, int n); // 시험용: 그때 만든 소리를 엿듣는다
/** fill 이 만드는 소리를 스피커로 내보낸다. going 이 꺼질 때까지 돌아오지 않는다. 스피커가 바뀌면 따라간다 */
void play(const std::function<void(float *, int)> &fill, const std::function<bool()> &going);
double delay(); // 만든 소리가 들릴 때까지의 초
/** 이 실에서 소리 풀기를 쓸 수 있게 한다 */
void enter();
} // namespace Audio
