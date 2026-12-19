// A stand-alone SDK consumer: no example, assets, SDL or project headers.
#include <array>
#include <memory>
#include <rift/client.hpp>
#include <rift/fx/draw.hpp>
#include <rift/fx/pulse.hpp>

int main() {
    using namespace rift;
    auto ui = std::make_unique<Ui>();
    std::array<fx::Mark, 32> marks{};
    const auto spark = fx::pulse(marks, {.age_ms = 96, .seed = 103, .palette = fx::jade});
    if (spark.particles != 16 || spark.dropped || spark.front().empty() || spark.ground().empty()) {
        return 1;
    }
    const auto v = Viewport::fit(390, 844, {}, 1);
    const Rect slot{156, 738, 64, 64};
    const fx::Grid grid{slot.center(), 1, v.scale};
    const auto result = compose(*ui, v, 0, {}, [&] {
        ui->control("ability.ward", "Ward", slot);
        ui->fill(slot, rgb(0x142839));
        fx::draw(*ui, spark.ground(), grid);
        ui->fill(slot.inset(19), rgb(0xdfbc79));
        fx::draw(*ui, spark.front(), grid);
    });
    const auto view = ui->view();
    return result == Error::ok && view.batches.size() == 1 && view.quads.size() >= 18 &&
                   view.find("ability.ward") && view.actionable(*view.find("ability.ward"))
               ? 0
               : 1;
}
