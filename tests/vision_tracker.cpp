#include "../src/vision_tracker.hpp"

#include <limits>
#include <vector>

static void check(bool ok) {
    if (!ok) throw std::runtime_error("Vision tracker check failed");
}

static bool near(float a, double b) { return std::abs(a-b) < 1e-5; }

// At 15 Hz: look at once, then every 400 ms, and on each frame after a loss.
static void schedule() {
    paw::vision::PairSearch search;
    int runs = 0;
    std::uint64_t t = 10000, before = 0;
    for (int i=0; i<150; ++i, t+=67) {
        if (!search.due(t)) continue;
        check(!before || (t-before >= 400 && t-before < 400+67));
        search.searched(before = t);
        ++runs;
    }
    check(runs == 25);
    search.searched(t);
    search.paired(t);
    for (int age : {67,134,201,250}) check(search.due(t+age));
    check(!search.due(t+251) && !search.due(t+399) && search.due(t+400));
}

// Frames of a camera, stamped by a clock that moves in 15.625 ms steps.
static int sampled(double fps, bool hand) {
    paw::vision::Sampling sampling;
    std::uint64_t due = 0;
    int runs = 0;
    for (int i=0; i<int(10*fps); ++i) {
        auto stamp = std::uint64_t(10000+std::floor(i*1000/fps/15.625)*15.625);
        if (stamp < due) continue;
        due = sampling.next(stamp, hand);
        ++runs;
    }
    return runs;
}

static void sampling() {
    check(sampled(30,true) == 300); // every frame
    check(sampled(60,true) >= 290 && sampled(60,true) <= 330);
    check(sampled(15,true) == 150);
    check(sampled(30,false) >= 35 && sampled(30,false) <= 41);
    paw::vision::Sampling lost;
    check(lost.next(1000,true) == 1020 && lost.next(1899,false) == 1919);
    check(lost.next(1900,false) == 2150);
}

int main() {
    schedule();
    sampling();
    paw::vision::Tracker tracker;
    std::vector<unsigned char> frame(192*160*3);
    for (int y=0; y<160; ++y) {
        for (int x=0; x<192; ++x) {
            auto pixel = frame.data()+3*(192*y+x);
            pixel[0] = 77;
            pixel[1] = static_cast<unsigned char>(y);
            pixel[2] = static_cast<unsigned char>(x);
        }
    }
    std::vector<float> input(224*224*3);
    float boxes[2016*18]{}, logits[2016]{}, raw[63]{}, points[63]{}, score{};
    auto locate = [&] { return tracker.locate(boxes, logits); };
    auto palm = [&] { tracker.preparePalm(frame.data(),192,160,input.data()); };
    auto hand = [&] { tracker.prepareHand(frame.data(),192,160,input.data()); };
    auto middle = input.data()+3*(112*224+112);

    palm();
    check(!tracker.tracking() && !locate());
    check(input[2] == 0 && near(input[3*(192*16+7)],7./255));
    // Two overlapping first-cell boxes, plus a distant last-cell candidate.
    for (int i : {0,1,2015}) {
        logits[i] = 2;
        boxes[18*i+2] = boxes[18*i+3] = 80;
        boxes[18*i+9] = -10;
    }
    boxes[18*0+0] = 88;
    boxes[18*1+0] = 96;
    boxes[18*0+1] = boxes[18*1+1] = 108;
    paw::vision::Tracker second;
    check(tracker.locate(boxes,logits,&second) && second.tracking());
    second.prepareHand(frame.data(),192,160,input.data());
    check(near(middle[0],184./255));
    logits[2015]=0;
    check(tracker.locate(boxes,logits,&second) && !second.tracking());
    logits[2015]=2;
    check(locate() && tracker.tracking());
    hand();
    check(near(middle[0],96./255) && near(middle[1],56./255));
    check(input[0] == 0 && input[1] == 0 && near(input[2],77./255));
    check(near(middle[3*7],103./255)); // 6.5 pixels, rounded before normalization

    for (int i=0; i<21; ++i) raw[3*i] = raw[3*i+1] = 112;
    raw[2] = -56;
    for (int i : {5,9,13}) raw[3*i] += 56;
    raw[12] = 0; // thumb tip outside the proximal bounds
    check(tracker.finish(raw,.4f,.25f,score,points));
    check(score == -.75f && near(points[0],.5) && near(points[1],56./160));
    check(near(points[2],-52./76.8) && near(points[15],148./192));
    hand();
    check(near(middle[0],127./255) && near(middle[1],56./255));
    check(tracker.finish(raw,1,.5f,score,points));
    check(score == .5f && near(points[0],127.2/192) && near(points[16],82./160));
    hand();
    check(!tracker.finish(raw,.399f,1,score,points) && !tracker.tracking());

    palm();
    logits[0] = logits[1] = .61f;
    logits[2015] = .62f;
    boxes[18*2015+8] = 10;
    boxes[18*2015+9] = 0;
    check(locate());
    hand();
    check(near(middle[0],191./255) && near(middle[1],159./255));
    check(tracker.finish(raw,1,1,score,points));
    check(near(points[0],224./192) && near(points[1],168./160));
    hand();
    raw[62] = std::numeric_limits<float>::quiet_NaN();
    try {
        tracker.finish(raw,0,1,score,points);
        check(false);
    } catch (const std::domain_error&) {
        check(!tracker.tracking());
    }

    unsigned char tiny[] = {0,0,0, 255,128,64};
    tracker.preparePalm(tiny,2,1,input.data());
    auto half = input.data()+3*(48*192+48);
    check(near(half[0],32./255) && near(half[1],64./255) && near(half[2],128./255));
}

