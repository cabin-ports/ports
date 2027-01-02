// C++ consumer: muxes a video and an audio track into memory with mkvmuxer
// and reads the file back with mkvparser.
#include "common/webmids.h"
#include "mkvmuxer/mkvmuxer.h"
#include "mkvmuxer/mkvmuxerutil.h"
#include "mkvparser/mkvparser.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

#define CHECK(cond)                                                   \
  do {                                                                \
    if (!(cond)) {                                                    \
      std::printf("main.cc:%d: check failed: %s\n", __LINE__, #cond); \
      ++failures;                                                     \
    }                                                                 \
  } while (0)

typedef std::vector<unsigned char> Bytes;

std::string str(const char* s) { return s != NULL ? s : "(null)"; }

// A seekable writer over a byte vector: Finalize() seeks back to patch sizes.
class MemoryWriter : public mkvmuxer::IMkvWriter {
 public:
  MemoryWriter() : pos_(0) {}

  mkvmuxer::int32 Write(const void* buf, mkvmuxer::uint32 len) override {
    if (pos_ + len > bytes.size())
      bytes.resize(static_cast<size_t>(pos_ + len));
    if (len > 0)
      std::memcpy(&bytes[static_cast<size_t>(pos_)], buf, len);
    pos_ += len;
    return 0;
  }
  mkvmuxer::int64 Position() const override { return pos_; }
  mkvmuxer::int32 Position(mkvmuxer::int64 position) override {
    if (position < 0)
      return -1;
    pos_ = position;
    return 0;
  }
  bool Seekable() const override { return true; }
  void ElementStartNotify(mkvmuxer::uint64 element_id,
                          mkvmuxer::int64 position) override {
    if (element_id == libwebm::kMkvCluster)
      cluster_starts.push_back(position);
  }

  Bytes bytes;
  std::vector<long long> cluster_starts;

 private:
  mkvmuxer::int64 pos_;
};

class MemoryReader : public mkvparser::IMkvReader {
 public:
  explicit MemoryReader(const Bytes& bytes) : bytes_(bytes) {}

  int Read(long long pos, long len, unsigned char* buf) override {
    if (pos < 0 || len < 0 ||
        pos + len > static_cast<long long>(bytes_.size()))
      return -1;
    if (len > 0)
      std::memcpy(buf, &bytes_[static_cast<size_t>(pos)], len);
    return 0;
  }
  int Length(long long* total, long long* available) override {
    *total = static_cast<long long>(bytes_.size());
    *available = *total;
    return 0;
  }

 private:
  const Bytes& bytes_;
};

const unsigned long long kMs = 1000000ULL;  // default timecode scale, in ns

struct Input {
  bool video;
  bool key;
  unsigned long long ms;
  Bytes payload;
};

}  // namespace

int main() {
  int major = -1, minor = -1, build = -1, revision = -1;
  mkvparser::GetVersion(major, minor, build, revision);
  CHECK(major == 1 && minor == 1 && build == 4 && revision == 0);
  mkvmuxer::int32 mmajor = -1, mminor = -1, mbuild = -1, mrevision = -1;
  mkvmuxer::GetVersion(&mmajor, &mminor, &mbuild, &mrevision);
  CHECK(mmajor == 0 && mminor == 3 && mbuild == 4 && mrevision == 0);

  // In timestamp order.  The audio frames are held back until the next video
  // frame, and the key frame at 80 ms starts a second cluster that also takes
  // the audio frame queued at 50 ms, so it starts at 50 ms.
  const Input inputs[] = {
      {true, true, 0, Bytes{0x10, 0x11, 0x12, 0x13, 0x14}},
      {false, true, 10, Bytes{0xa0, 0xa1, 0xa2}},
      {true, false, 40, Bytes{0x20, 0x21, 0x22, 0x23}},
      {false, true, 50, Bytes{0xb0, 0xb1}},
      {true, true, 80, Bytes{0x30, 0x31, 0x32, 0x33, 0x34, 0x35}},
      {false, true, 90, Bytes{0xc0}},
  };
  const size_t kInputs = sizeof(inputs) / sizeof(inputs[0]);

  MemoryWriter writer;
  {
    mkvmuxer::Segment segment;
    CHECK(segment.Init(&writer));
    segment.GetSegmentInfo()->set_writing_app("cabin-ports consumer");
    const unsigned long long video = segment.AddVideoTrack(320, 240, 0);
    const unsigned long long audio = segment.AddAudioTrack(48000, 2, 0);
    CHECK(video == 1);
    CHECK(audio == 2);
    for (size_t i = 0; i < kInputs; ++i) {
      const Input& in = inputs[i];
      CHECK(segment.AddFrame(in.payload.data(), in.payload.size(),
                             in.video ? video : audio, in.ms * kMs, in.key));
    }
    CHECK(segment.Finalize());
  }
  CHECK(writer.cluster_starts.size() == 2);

  MemoryReader reader(writer.bytes);
  long long pos = 0;
  mkvparser::EBMLHeader header;
  CHECK(header.Parse(&reader, pos) == 0);
  CHECK(str(header.m_docType) == "webm");
  CHECK(header.m_docTypeVersion == 4);

  mkvparser::Segment* parsed = NULL;
  CHECK(mkvparser::Segment::CreateInstance(&reader, pos, parsed) == 0);
  if (parsed == NULL) {
    std::printf("no segment\n");
    return 1;
  }
  if (parsed->Load() != 0) {
    std::printf("Load() failed\n");
    delete parsed;
    return 1;
  }

  const mkvparser::SegmentInfo* info = parsed->GetInfo();
  CHECK(info->GetTimeCodeScale() == 1000000);
  CHECK(str(info->GetMuxingAppAsUTF8()) == "libwebm-0.3.4.0");
  CHECK(str(info->GetWritingAppAsUTF8()) == "cabin-ports consumer");

  const mkvparser::Tracks* tracks = parsed->GetTracks();
  CHECK(tracks->GetTracksCount() == 2);
  const mkvparser::Track* vtrack = tracks->GetTrackByNumber(1);
  const mkvparser::Track* atrack = tracks->GetTrackByNumber(2);
  CHECK(vtrack != NULL && vtrack->GetType() == mkvparser::Track::kVideo);
  CHECK(atrack != NULL && atrack->GetType() == mkvparser::Track::kAudio);
  if (vtrack == NULL || atrack == NULL) {
    std::printf("missing tracks\n");
    delete parsed;
    return 1;
  }
  CHECK(str(vtrack->GetCodecId()) == "V_VP8");
  CHECK(str(atrack->GetCodecId()) == "A_VORBIS");
  const mkvparser::VideoTrack* v =
      static_cast<const mkvparser::VideoTrack*>(vtrack);
  CHECK(v->GetWidth() == 320 && v->GetHeight() == 240);
  const mkvparser::AudioTrack* a =
      static_cast<const mkvparser::AudioTrack*>(atrack);
  CHECK(a->GetSamplingRate() == 48000.0 && a->GetChannels() == 2);

  // The blocks lie in input order, the first three in the first cluster.
  const int kCluster[] = {0, 0, 0, 1, 1, 1};
  const unsigned long long kClusterMs[] = {0, 50};
  CHECK(parsed->GetCount() == 2);
  const mkvparser::Cluster* clusters[2] = {NULL, NULL};
  size_t block = 0;
  int cluster_index = 0;
  for (const mkvparser::Cluster* cluster = parsed->GetFirst();
       cluster != NULL && !cluster->EOS();
       cluster = parsed->GetNext(cluster), ++cluster_index) {
    if (cluster_index >= 2) {
      CHECK(cluster_index < 2);
      break;
    }
    clusters[cluster_index] = cluster;
    CHECK(cluster->GetTime() ==
          static_cast<long long>(kClusterMs[cluster_index] * kMs));
    CHECK(writer.cluster_starts.size() == 2 &&
          cluster->m_element_start ==
              writer.cluster_starts[static_cast<size_t>(cluster_index)]);
    const mkvparser::BlockEntry* entry = NULL;
    CHECK(cluster->GetFirst(entry) == 0);
    while (entry != NULL && !entry->EOS()) {
      const mkvparser::Block* b = entry->GetBlock();
      CHECK(block < kInputs);
      if (block >= kInputs)
        break;
      const Input& in = inputs[block];
      CHECK(kCluster[block] == cluster_index);
      CHECK(b->GetTrackNumber() == (in.video ? 1 : 2));
      CHECK(b->GetTime(cluster) == static_cast<long long>(in.ms * kMs));
      CHECK(b->IsKey() == in.key);
      CHECK(b->GetFrameCount() == 1);
      const mkvparser::Block::Frame& f = b->GetFrame(0);
      CHECK(f.len == static_cast<long>(in.payload.size()));
      Bytes data(static_cast<size_t>(f.len));
      CHECK(f.Read(&reader, data.data()) == 0);
      CHECK(data == in.payload);
      ++block;
      CHECK(cluster->GetNext(entry, entry) == 0);
    }
  }
  CHECK(block == kInputs);
  CHECK(cluster_index == 2);

  // One cue point per cluster, at its video key frame: the first block of the
  // first cluster and the second block of the second.
  const mkvparser::Cues* cues = parsed->GetCues();
  CHECK(cues != NULL);
  if (cues != NULL && clusters[1] != NULL) {
    while (!cues->DoneParsing())
      cues->LoadCuePoint();
    CHECK(cues->GetCount() == 2);
    const long long kCueMs[] = {0, 80};
    const long long kCueBlock[] = {1, 2};
    int n = 0;
    for (const mkvparser::CuePoint* cue = cues->GetFirst(); cue != NULL;
         cue = cues->GetNext(cue), ++n) {
      if (n >= 2) {
        CHECK(n < 2);
        break;
      }
      CHECK(cue->GetTime(parsed) == kCueMs[n] * static_cast<long long>(kMs));
      const mkvparser::CuePoint::TrackPosition* tp = cue->Find(vtrack);
      CHECK(tp != NULL && cue->Find(atrack) == NULL);
      if (tp != NULL) {
        CHECK(tp->m_track == 1);
        CHECK(tp->m_block == kCueBlock[n]);
        CHECK(tp->m_pos == clusters[n]->GetPosition());
      }
    }
    CHECK(n == 2);
  }

  delete parsed;
  if (failures != 0) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::printf("libwebm: %d blocks in 2 clusters muxed and parsed back\n",
              static_cast<int>(kInputs));
  return 0;
}
