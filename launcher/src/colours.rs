//! The colours of the OpenGL modes, `Graphics.OpenGL.Colors.*`. The file has
//! every value in thousandths. A key for two of them has the second one
//! times 65536 added (`LoadOpenGlOptions` in hdoptions.cpp).
use crate::{
    art,
    options::{self, Mode},
    player::Player,
    theme::*,
};
use eframe::egui::{self, Color32, Mesh, Painter, Rect, ScrollArea, Sense, Slider, Ui, pos2, vec2};

/// A fraction from 0 to 1.
#[derive(Clone, Copy, Debug, Eq, Ord, PartialEq, PartialOrd)]
struct Thousandths(u16);

impl Thousandths {
    const NONE: Self = Self(0);
    const HALF: Self = Self(500);
    const FULL: Self = Self(1000);

    fn new(value: u32) -> Self {
        Self(value.min(1000) as u16)
    }

    /// The nearest place on a slider of so many steps, as the game's own
    /// dialog has them.
    fn step(self, steps: i32) -> i32 {
        (i32::from(self.0) * steps + 500) / 1000
    }

    fn from_step(step: i32, steps: i32) -> Self {
        Self::new(((step.max(0) * 1000 + steps / 2) / steps) as u32)
    }

    fn fraction(self) -> f32 {
        f32::from(self.0) / 1000.0
    }
}

fn split(both: i32) -> (Thousandths, Thousandths) {
    let bits = both as u32;
    (
        Thousandths::new(bits & 0xffff),
        Thousandths::new(bits >> 16),
    )
}

fn join(first: Thousandths, second: Thousandths) -> i32 {
    i32::from(first.0) | (i32::from(second.0) << 16)
}

/// Two levels, the left one the smaller.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
struct Ends {
    left: Thousandths,
    right: Thousandths,
}

impl Ends {
    const WHOLE: Self = Self {
        left: Thousandths::NONE,
        right: Thousandths::FULL,
    };

    fn read(both: i32) -> Self {
        let (left, right) = split(both);
        if left < right {
            Self { left, right }
        } else {
            // The game takes no other pair.
            Self::WHOLE
        }
    }
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
struct Levels {
    input: Ends,
    gamma: Thousandths,
    output: Ends,
}

impl Levels {
    const NEUTRAL: Self = Self {
        input: Ends::WHOLE,
        gamma: Thousandths::HALF,
        output: Ends::WHOLE,
    };

    /// ```text
    /// 1 |          ____ output right
    ///   |        /                    input left and below becomes
    ///   |      /   bent by gamma      output left, input right and above
    ///   |    /                        output right
    ///   |___/ output left
    /// 0 +---|------|---- 1
    ///  input left  right
    /// ```
    fn through(self, value: f32) -> f32 {
        let (left, right) = (self.input.left.fraction(), self.input.right.fraction());
        let value = ((value - left) / (right - left)).clamp(0.0, 1.0);
        let bent = value.powf(1.0 / curve(self.gamma).max(0.000_001));
        let (left, right) = (self.output.left.fraction(), self.output.right.fraction());
        (left + bent * (right - left)).clamp(0.0, 1.0)
    }
}

/// `OpenGlGammaCurve`: 1 for the middle, 10 for the right end.
fn curve(gamma: Thousandths) -> f32 {
    (gamma.fraction() * 2.0).powf(3.32)
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Channel {
    All,
    Red,
    Green,
    Blue,
}

impl Channel {
    const EVERY: [Self; 4] = [Self::All, Self::Red, Self::Green, Self::Blue];

    fn title(self) -> &'static str {
        match self {
            Self::All => "All",
            Self::Red => "Red",
            Self::Green => "Green",
            Self::Blue => "Blue",
        }
    }

    /// Input, gamma and output.
    fn keys(self) -> [&'static str; 3] {
        match self {
            Self::All => [
                "Graphics.OpenGL.Colors.RgbInput",
                "Graphics.OpenGL.Colors.RgbGamma",
                "Graphics.OpenGL.Colors.RgbOutput",
            ],
            Self::Red => [
                "Graphics.OpenGL.Colors.RedInput",
                "Graphics.OpenGL.Colors.RedGamma",
                "Graphics.OpenGL.Colors.RedOutput",
            ],
            Self::Green => [
                "Graphics.OpenGL.Colors.GreenInput",
                "Graphics.OpenGL.Colors.GreenGamma",
                "Graphics.OpenGL.Colors.GreenOutput",
            ],
            Self::Blue => [
                "Graphics.OpenGL.Colors.BlueInput",
                "Graphics.OpenGL.Colors.BlueGamma",
                "Graphics.OpenGL.Colors.BlueOutput",
            ],
        }
    }
}

const HUE_SATURATION: &str = "Graphics.OpenGL.Colors.HueSat";

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
struct Colours {
    hue: Thousandths,
    saturation: Thousandths,
    all: Levels,
    red: Levels,
    green: Levels,
    blue: Levels,
}

impl Colours {
    const NEUTRAL: Self = Self {
        hue: Thousandths::HALF,
        saturation: Thousandths::HALF,
        all: Levels::NEUTRAL,
        red: Levels::NEUTRAL,
        green: Levels::NEUTRAL,
        blue: Levels::NEUTRAL,
    };

    fn read(number: impl Fn(&str) -> Option<i32>) -> Self {
        let levels = |channel: Channel| {
            let [input, gamma, output] = channel.keys();
            let ends = |key| number(key).map_or(Ends::WHOLE, Ends::read);
            let gamma = number(gamma).map_or(Thousandths::HALF, |gamma| {
                Thousandths::new(gamma.max(0) as u32)
            });
            Levels {
                input: ends(input),
                gamma,
                output: ends(output),
            }
        };
        let both = number(HUE_SATURATION).map(split);
        let (hue, saturation) = both.unwrap_or((Thousandths::HALF, Thousandths::HALF));
        Self {
            hue,
            saturation,
            all: levels(Channel::All),
            red: levels(Channel::Red),
            green: levels(Channel::Green),
            blue: levels(Channel::Blue),
        }
    }

    /// Every key with its number.
    fn numbers(&self) -> Vec<(&'static str, i32)> {
        let mut numbers = vec![(HUE_SATURATION, join(self.hue, self.saturation))];
        for channel in Channel::EVERY {
            let levels = self.levels(channel);
            let [input, gamma, output] = channel.keys();
            numbers.extend([
                (input, join(levels.input.left, levels.input.right)),
                (gamma, i32::from(levels.gamma.0)),
                (output, join(levels.output.left, levels.output.right)),
            ]);
        }
        numbers
    }

    fn levels(&self, channel: Channel) -> Levels {
        match channel {
            Channel::All => self.all,
            Channel::Red => self.red,
            Channel::Green => self.green,
            Channel::Blue => self.blue,
        }
    }

    fn levels_mut(&mut self, channel: Channel) -> &mut Levels {
        match channel {
            Channel::All => &mut self.all,
            Channel::Red => &mut self.red,
            Channel::Green => &mut self.green,
            Channel::Blue => &mut self.blue,
        }
    }

    /// `AdjustColor` of the game's last OpenGL program (openglshaders.cpp).
    fn adjust(&self, colour: [f32; 3]) -> [f32; 3] {
        let [r, g, b] = colour;
        let mut colour = colour;
        // The way is an angle although the spline is made for 0 to 1, as in
        // the HD edition.
        let way = (self.hue.fraction() * 2.0 - 1.0) * std::f32::consts::PI;
        let turn = |before: [f32; 3], here: [f32; 3], after: [f32; 3]| {
            std::array::from_fn(|i| {
                let (before, here, after) = (before[i], here[i], after[i]);
                here + 0.5
                    * way
                    * (after - before
                        + way * (before - 5.0 * here + 4.0 * after + 3.0 * way * (here - after)))
            })
        };
        match self.hue.cmp(&Thousandths::HALF) {
            std::cmp::Ordering::Less => colour = turn([g, b, r], [b, r, g], [r, g, b]),
            std::cmp::Ordering::Greater => colour = turn([b, r, g], [r, g, b], [g, b, r]),
            std::cmp::Ordering::Equal => {}
        }
        let grey = colour.iter().sum::<f32>() / 3.0;
        let strength = (self.saturation.fraction() * 2.0).powf(3.0_f32.log2());
        let each = [self.red, self.green, self.blue];
        std::array::from_fn(|i| {
            let mixed = grey + strength * (colour[i] - grey);
            self.all.through(each[i].through(mixed))
        })
    }

    fn shown(&self, colour: Color32) -> Color32 {
        let part = |value: u8| f32::from(value) / 255.0;
        let [r, g, b] = self.adjust([part(colour.r()), part(colour.g()), part(colour.b())]);
        let part = |value: f32| (value * 255.0 + 0.5) as u8;
        Color32::from_rgb(part(r), part(g), part(b))
    }
}

/// The page remembers which channel the sliders are for.
pub fn show(ui: &mut Ui, player: &mut Player, channel: &mut Channel) {
    let before = Colours::read(|key| player.raw(key));
    let mut colours = before;
    ui.columns(2, |cols| {
        panel().show(&mut cols[0], |ui| {
            ui.set_min_size(ui.available_size());
            ScrollArea::vertical()
                .auto_shrink([false, false])
                .id_salt("colours")
                .show(ui, |ui| {
                    heading(ui, "Colour adjustment");
                    if !player.mode().open_gl() {
                        ui.colored_label(GOLD, "Only the two OpenGL modes use these colours.");
                        // A column would stretch the button.
                        ui.horizontal(|ui| {
                            if tool(ui, "Use OpenGL, 32 bits").clicked() {
                                player.set(&options::MODE, Mode::OpenGl32.number());
                            }
                        });
                    }
                    sliders(ui, &mut colours, channel);
                });
        });
        panel().show(&mut cols[1], |ui| {
            ui.set_min_size(ui.available_size());
            preview(ui, &colours);
        });
    });
    // Neutral colours are written like any others, as the game's own Reset
    // does.
    for ((key, old), (_, new)) in before.numbers().into_iter().zip(colours.numbers()) {
        if old != new {
            player.set_number(key, 0, new);
        }
    }
}

const LEVELS: i32 = 255;
const DEGREES: i32 = 360;

fn sliders(ui: &mut Ui, colours: &mut Colours, channel: &mut Channel) {
    ui.spacing_mut().slider_width = (ui.available_width() - 175.0).max(80.0);
    let line = |ui: &mut Ui, name: &str, slider: Slider| {
        ui.horizontal(|ui| {
            let height = ui.spacing().interact_size.y;
            let words = egui::Label::new(name).selectable(false);
            ui.allocate_ui_with_layout(
                vec2(88.0, height),
                egui::Layout::left_to_right(egui::Align::Center),
                |ui| {
                    ui.set_min_width(88.0);
                    ui.add(words);
                },
            );
            ui.add(slider).changed()
        })
        .inner
    };
    let half = DEGREES / 2;
    let mut degrees = colours.hue.step(DEGREES) - half;
    let hue = Slider::new(&mut degrees, -half..=half).suffix("°");
    if line(ui, "Hue", hue) {
        colours.hue = Thousandths::from_step(degrees + half, DEGREES);
    }
    let mut saturation = i32::from(colours.saturation.0);
    let slider =
        Slider::new(&mut saturation, 0..=1000).custom_formatter(|n, _| format!("{:.2}", n / 500.0));
    if line(ui, "Saturation", slider) {
        colours.saturation = Thousandths::from_step(saturation, 1000);
    }

    ui.add_space(6.0);
    caption(ui, "LEVELS OF");
    ui.horizontal(|ui| {
        for choice in Channel::EVERY {
            ui.selectable_value(channel, choice, choice.title());
        }
    });
    let levels = colours.levels_mut(*channel);
    ends(ui, ["Input left", "Input right"], &mut levels.input, line);
    let mut gamma = i32::from(levels.gamma.0);
    let slider = Slider::new(&mut gamma, 0..=1000).custom_formatter(|n, _| {
        let gamma = Thousandths::from_step(n as i32, 1000);
        format!("{:.2}", curve(gamma))
    });
    if line(ui, "Gamma", slider) {
        levels.gamma = Thousandths::from_step(gamma, 1000);
    }
    let names = ["Output left", "Output right"];
    ends(ui, names, &mut levels.output, line);
    ui.add_space(6.0);
    ui.horizontal(|ui| {
        if enabled_tool(ui, *colours != Colours::NEUTRAL, "The game's own colours").clicked() {
            *colours = Colours::NEUTRAL;
        }
    });
}

/// Two sliders that stop one step before each other.
fn ends(
    ui: &mut Ui,
    names: [&str; 2],
    ends: &mut Ends,
    line: impl Fn(&mut Ui, &str, Slider) -> bool,
) {
    let (mut left, mut right) = (ends.left.step(LEVELS), ends.right.step(LEVELS));
    if line(ui, names[0], Slider::new(&mut left, 0..=LEVELS)) {
        ends.left = Thousandths::from_step(left.min(right - 1), LEVELS);
    }
    if line(ui, names[1], Slider::new(&mut right, 0..=LEVELS)) {
        ends.right = Thousandths::from_step(right.max(left + 1), LEVELS);
    }
}

fn preview(ui: &mut Ui, colours: &Colours) {
    let size = ui.available_size();
    let (area, _) = ui.allocate_exact_size(size, Sense::hover());
    let p = ui.painter_at(area);
    let split = area.top() + area.height() * 0.56;
    let half = area.center().x;
    let top = area.with_max_y(split - 8.0);
    for (name, place, colours) in [
        (
            "The game's colours",
            top.with_max_x(half - 5.0),
            &Colours::NEUTRAL,
        ),
        ("With these settings", top.with_min_x(half + 5.0), colours),
    ] {
        p.text(
            place.left_top(),
            egui::Align2::LEFT_TOP,
            name,
            egui::FontId::proportional(13.0),
            MUTED,
        );
        test_picture(&p, place.with_min_y(place.top() + 20.0), colours);
    }
    curves(&p, area.with_min_y(split + 4.0), colours);
}

/// ```text
/// +--+--+--+--+--+--+
/// |  colour bars    |   from dark to light
/// +--+--+--+--+--+--+
/// |  land           |   the colours of the plan
/// +-----------------+
/// |  grey           |   from black to white
/// +-----------------+
/// ```
fn test_picture(p: &Painter, area: Rect, colours: &Colours) {
    const BARS: [u32; 6] = [0xd02020, 0xd0a020, 0x30a030, 0x20a0a0, 0x3040d0, 0xa030a0];
    let bars = area.with_max_y(area.top() + area.height() * 0.45);
    let grey = area.with_min_y(area.bottom() - area.height() * 0.16);
    let land = Rect::from_min_max(bars.left_bottom(), grey.right_top());
    let width = bars.width() / BARS.len() as f32;
    let mut mesh = Mesh::default();
    const STEPS: usize = 16;
    for (i, bar) in BARS.into_iter().enumerate() {
        for step in 0..STEPS {
            let light = step as f32 / (STEPS - 1) as f32;
            let colour = if light < 0.5 {
                Color32::BLACK.lerp_to_gamma(rgb(bar), light * 2.0)
            } else {
                rgb(bar).lerp_to_gamma(Color32::WHITE, light * 2.0 - 1.0)
            };
            let height = bars.height() / STEPS as f32;
            let at = bars.min + vec2(i as f32 * width, step as f32 * height);
            let cell = Rect::from_min_size(at, vec2(width, height + 0.5));
            mesh.add_colored_rect(cell, colours.shown(colour));
        }
    }
    let cell = land.height() / 7.0;
    let columns = (land.width() / cell).ceil() as i32;
    for row in 0..7 {
        for column in 0..columns {
            let at = land.min + vec2(column as f32, row as f32) * cell;
            let place = Rect::from_min_size(at, vec2(cell, cell)).intersect(land);
            mesh.add_colored_rect(place, colours.shown(art::land(column, row)));
        }
    }
    const GREYS: usize = 32;
    for step in 0..GREYS {
        let width = grey.width() / GREYS as f32;
        let level = (step * 255 / (GREYS - 1)) as u8;
        let at = grey.min + vec2(step as f32 * width, 0.0);
        let cell = Rect::from_min_size(at, vec2(width + 0.5, grey.height()));
        mesh.add_colored_rect(cell, colours.shown(Color32::from_gray(level)));
    }
    p.add(mesh);
    border(p, area, EDGE);
}

/// What becomes of each level of red, green and blue, from the darkest on
/// the left to the lightest on the right.
fn curves(p: &Painter, area: Rect, colours: &Colours) {
    let text = egui::FontId::proportional(13.0);
    p.text(
        area.left_top(),
        egui::Align2::LEFT_TOP,
        "What becomes of each level",
        text,
        MUTED,
    );
    let area = area.with_min_y(area.top() + 20.0);
    p.rect_filled(area, 0, SHADE);
    for quarter in 1..4 {
        let part = quarter as f32 / 4.0;
        let line = (1.0, rgb(0x2a2219));
        p.vline(area.left() + part * area.width(), area.y_range(), line);
        p.hline(area.x_range(), area.top() + part * area.height(), line);
    }
    let at = |x: f32, y: f32| {
        pos2(
            area.left() + x * area.width(),
            area.bottom() - 2.0 - y * (area.height() - 4.0),
        )
    };
    let each = [
        (colours.red, 0xe05a4a),
        (colours.green, 0x62c06a),
        (colours.blue, 0x6a8cf0),
    ];
    let same = each.iter().all(|(levels, _)| *levels == colours.red);
    for (levels, colour) in each {
        const POINTS: usize = 96;
        let points = (0..=POINTS)
            .map(|i| {
                let level = i as f32 / POINTS as f32;
                at(level, colours.all.through(levels.through(level)))
            })
            .collect();
        let colour = if same { IVORY } else { rgb(colour) };
        p.add(egui::Shape::line(
            points,
            egui::Stroke::new(1.8_f32, colour),
        ));
    }
    border(p, area, EDGE);
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::ini::{Document, Value};

    fn read(document: &Document) -> Colours {
        Colours::read(|key| document.number(key, 0))
    }

    #[test]
    fn nothing_in_the_file_is_neutral() {
        assert_eq!(read(&Document::default()), Colours::NEUTRAL);
    }

    #[test]
    fn colours_are_written_and_read_back() {
        let mut colours = Colours::NEUTRAL;
        colours.hue = Thousandths::from_step(10 + 180, DEGREES);
        colours.saturation = Thousandths(730);
        colours.green.gamma = Thousandths(1000);
        colours.all.input.left = Thousandths::from_step(16, LEVELS);
        colours.blue.output.right = Thousandths::from_step(200, LEVELS);
        let mut document = Document::default();
        for (key, number) in colours.numbers() {
            document.set(key, 0, Value::Number(number));
        }
        let again = Document::parse(&document.text());
        assert_eq!(read(&again), colours);
        // 1000 in the high half, 63 in the low one, as SplitThousandths.
        let input = again.number("Graphics.OpenGL.Colors.RgbInput", 0);
        assert_eq!(input, Some((1000 << 16) | 63));
    }

    #[test]
    fn strange_numbers_are_read_as_the_game_reads_them() {
        assert_eq!(Ends::read(500 | (500 << 16)), Ends::WHOLE);
        assert_eq!(Ends::read(900 | (100 << 16)), Ends::WHOLE);
        assert_eq!(Ends::read(-1), Ends::WHOLE);
        let sample = Document::parse(b"<Graphics.OpenGL.Colors.RedGamma> = -5");
        assert_eq!(read(&sample).red.gamma, Thousandths::NONE);
    }

    #[test]
    fn slider_steps_survive_the_thousandths() {
        for steps in [LEVELS, DEGREES] {
            for step in 0..=steps {
                assert_eq!(Thousandths::from_step(step, steps).step(steps), step);
            }
        }
    }

    #[test]
    fn neutral_colours_change_nothing() {
        for colour in [0x000000, 0xffffff, 0x123456, 0xd0a020] {
            assert_eq!(Colours::NEUTRAL.shown(rgb(colour)), rgb(colour));
        }
        let mut grey = Colours::NEUTRAL;
        grey.saturation = Thousandths::NONE;
        let shown = grey.shown(rgb(0x3060c0));
        assert!(shown.r() == shown.g() && shown.g() == shown.b());
    }
}
