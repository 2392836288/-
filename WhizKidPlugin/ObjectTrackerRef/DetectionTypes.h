#pragma once

struct BoundingBox {
    float x = 0;
    float y = 0;
    float width = 0;
    float height = 0;
};

struct DetectionObject {
    BoundingBox bbox;
    int label = 0;
    float prob = 0;
    int track_id = -1;
};
