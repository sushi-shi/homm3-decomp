// The abstract progress sink driven by Complete's random-map generator (the
// game's type_map_creation_bar and the map editor's generation dialog derive
// from it).
#ifndef HOMM3_PROGRESS_BAR_H
#define HOMM3_PROGRESS_BAR_H

class type_progress_bar {
public:
    int m_steps;
    int m_done;

    type_progress_bar(int totalSteps);
    virtual ~type_progress_bar();
    virtual void setTotal(int totalSteps);
    virtual void advance(int amount) = 0;
};

#endif
