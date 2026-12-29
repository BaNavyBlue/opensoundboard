/*
    Carries sound between two devices that each have a clock of their own.

    Two devices set to 48000 Hz really run at, say, 48001 and 47998.  Pass
    blocks straight from one to the other and every few minutes there's one too
    many or one too few: a click.  So this keeps a little sound waiting, and
    the reader plays it a hair faster or slower to keep that much there.

    One thread writes and one reads; neither ever waits.  Both say what time it
    is, in seconds, on the same clock.  How much is waiting goes up and down
    with every block, and from the times the reader works out how much there'd
    be if the sound came in evenly.

    How much it has to keep depends on the devices.  Some say they do 10 ms at
    a time and then hand over two blocks every 20.  So each side measures how
    far it strays from an even flow, and it keeps enough for both at their
    worst.  It's silent for the first moment, while it finds out.
*/

#ifndef DRIFT_BUFFER_H
#define DRIFT_BUFFER_H

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <vector>

class DRIFT_BUFFER{
    public:
        // Only while nobody is using it.
        void reset(int channel_count, int sample_rate)
        {
            channels = channel_count;
            rate = sample_rate;
            target = 0.0;
            watched = 0.0;
            writing = reading = SWING();
            write_swing = 0.0;
            size = 1;
            while(size < (std::size_t)(rate * MOST_LATE * 8)){
                size *= 2;
            }
            ring.assign(size * channels, 0.0f);
            make_curve();
            written = taken = 0;
            wrote_at = 0.0;
            between = 0.0;
            error = 0.0;
            running = false;
        }

        // Frames are channels floats each, one after the other.  What doesn't
        // fit, because nobody is reading, is dropped.
        void write(const float *frames, std::size_t count, double now)
        {
            std::size_t in = written.load(std::memory_order_relaxed);
            count = std::min(count, size - (in - taken.load(std::memory_order_acquire)));
            for(std::size_t i = 0; i < count; i++){
                float *to = &ring[((in + i) & (size - 1)) * channels];
                std::copy_n(frames + i * channels, channels, to);
            }
            write_swing.store(writing.add(count, now, rate), std::memory_order_relaxed);
            wrote_at.store(now, std::memory_order_relaxed);
            written.store(in + count, std::memory_order_release);
        }

        // Always fills frames: with silence while there's nothing to play.
        // Returns false if it had to do that.
        bool read(float *frames, std::size_t count, double now)
        {
            std::size_t in = written.load(std::memory_order_acquire), out = taken.load(std::memory_order_relaxed);
            // What came in since the last block was written, if it were even
            double since = std::clamp(now - wrote_at.load(std::memory_order_relaxed), 0.0, MOST_LATE);
            double waiting = (double)(in - out) - between + since * rate;
            target = write_swing.load(std::memory_order_relaxed) + reading.add(count, now, rate) + TAPS + rate * SPARE;
            if(watched < WATCH){
                // Nothing to learn from until there's something to read
                watched += in > 0 ? (double)count / rate : 0.0;
                std::fill_n(frames, count * channels, 0.0f);
                return false;
            }
            if(!running || waiting > target + rate * 0.1){
                // Starting, or far behind: begin again with what's newest
                std::size_t keep = (std::size_t)(target - since * rate);
                if(in - out < keep){
                    if(!running){
                        std::fill_n(frames, count * channels, 0.0f);
                        return false;
                    }
                } else {
                    out = in - keep;
                    between = 0.0;
                    error = 0.0;
                    running = true;
                    waiting = target;
                }
            }

            // Take out half the difference in about a second
            double block = (double)count / rate;
            error += (waiting - target - error) * std::min(block / 0.5, 1.0);
            double speed = 1.0 + std::clamp(error / (rate * 2.0), -FASTEST, FASTEST);

            for(std::size_t i = 0; i < count; i++){
                if(in - out < TAPS){
                    // Nothing came: stop, and wait until there's enough again
                    std::fill_n(frames + i * channels, (count - i) * channels, 0.0f);
                    running = false;
                    taken.store(out, std::memory_order_release);
                    return false;
                }
                // Between the frames REACH - 1 and REACH from out: weigh the ones
                // around the place, with the weights for the nearest two of STEPS
                float *to = frames + i * channels;
                std::fill_n(to, channels, 0.0f);
                double place = between * STEPS;
                int step = (int)place;
                float part = (float)(place - step);
                const float *weights = &curve[step * TAPS], *next = weights + TAPS;
                for(int tap = 0; tap < TAPS; tap++){
                    const float *from = &ring[((out + tap) & (size - 1)) * channels];
                    float weight = weights[tap] + (next[tap] - weights[tap]) * part;
                    for(int c = 0; c < channels; c++){
                        to[c] += from[c] * weight;
                    }
                }
                between += speed;
                std::size_t whole = (std::size_t)between;
                between -= whole;
                out += whole;
            }
            taken.store(out, std::memory_order_release);
            return true;
        }

    private:
        static constexpr int REACH = 8, TAPS = REACH * 2;   // frames each way
        static constexpr int STEPS = 256;                   // places between two frames
        static constexpr double FASTEST = 0.005;            // under a tenth of a semitone
        // Seconds: how long to watch, how much to keep besides what was seen,
        // and how long without a block is stuck, and not just uneven
        static constexpr double WATCH = 0.2, SPARE = 0.003, MOST_LATE = 0.05;

        // How far one side gets from an even flow, in frames: from the least
        // it had done before a block to the most it had after one.  Even one
        // that's always on time strays by a block.
        struct SWING {
            double began = 0.0, last = -1.0, done = 0.0, low = 0.0, high = 0.0, widest = 0.0;
            double add(std::size_t count, double now, int rate)
            {
                // A new look every quarter second, so the clocks' drift doesn't count
                if(last < 0.0 || now - last > MOST_LATE || now - began > 0.25){
                    began = now;
                    done = low = high = 0.0;
                }
                last = now;
                double even = (now - began) * rate;
                low = std::min(low, done - even);
                done += count;
                high = std::max(high, done - even);
                widest = std::max(widest, std::min(high - low, rate * MOST_LATE));
                return widest;
            }
        };

        // A sinc under Blackman's window, for each step
        void make_curve()
        {
            const double pi = 3.14159265358979323846;
            curve.resize((STEPS + 1) * TAPS);
            for(int step = 0; step <= STEPS; step++){
                double sum = 0.0;
                for(int tap = 0; tap < TAPS; tap++){
                    double x = tap - (REACH - 1) - (double)step / STEPS, along = x / REACH;
                    double window = 0.42 + 0.5 * std::cos(pi * along) + 0.08 * std::cos(2 * pi * along);
                    double weight = std::fabs(x) < 1e-9 ? 1.0 : std::sin(pi * x) / (pi * x) * window;
                    curve[step * TAPS + tap] = (float)weight;
                    sum += weight;
                }
                for(int tap = 0; tap < TAPS; tap++){
                    curve[step * TAPS + tap] /= (float)sum;
                }
            }
        }

        int channels = 1, rate = 48000;
        std::size_t size = 0;
        std::vector<float> ring, curve;
        std::atomic<std::size_t> written{0}, taken{0};     // frames since reset()
        std::atomic<double> wrote_at{0.0}, write_swing{0.0};
        SWING writing;          // the writer's own
        // The reader's own
        SWING reading;
        double target = 0.0;    // frames to keep waiting
        double watched = 0.0;   // seconds, up to WATCH
        double between = 0.0;   // how far past the frame it's at
        double error = 0.0;     // frames too many, smoothed
        bool running = false;
};

#endif // DRIFT_BUFFER_H
