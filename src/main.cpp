#include <rcl/rcl.h>
#include <rclc/rclc.h>
#include <rclc/executor.h>
#include <std_msgs/msg/int32.h>
#include <rmw_microros/rmw_microros.h>
#include <uxr/client/util/time.h> // Utile pour le transport

#include <string.h>
#include <math.h>
#include <vector>
#include <cstdlib>
#include <stdio.h>

#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "libraries/pico_display_28/pico_display_28.hpp"
#include "drivers/st7789/st7789.hpp"
#include "libraries/pico_graphics/pico_graphics.hpp"
#include "libraries/rgbled/rgbled.hpp"
#include "libraries/button/button.hpp"
// --- CORRECTIF POUR L'ERREUR CLOCK_GETTIME ---
#include <sys/time.h>

extern "C" int clock_gettime(clockid_t unused, struct timespec *tp)
{
    uint64_t now = time_us_64();
    tp->tv_sec = now / 1000000;
    tp->tv_nsec = (now % 1000000) * 1000;
    return 0;
}

using namespace pimoroni;

// --- CONFIGURATION ---
const uint LANCEUR_PIN = 2;
ST7789 st7789(320, 240, ROTATE_90, false, get_spi_pins(BG_SPI_FRONT));
PicoGraphics_PenRGB332 graphics(st7789.width, st7789.height, nullptr);

RGBLED led(PicoDisplay28::LED_R, PicoDisplay28::LED_G, PicoDisplay28::LED_B);
Button btn_a(PicoDisplay28::A);
Button btn_b(PicoDisplay28::B);
Button btn_x(PicoDisplay28::X);
Button btn_y(PicoDisplay28::Y);

// --- STRUCTURES MICRO-ROS ---
rcl_publisher_t publisher;
std_msgs__msg__Int32 msg;
rclc_support_t support;
rcl_allocator_t allocator;
rcl_node_t node;

// --- CODES MICRO-ROS (VALEURS) ---
const int MSG_MATCH_START = 1;
const int MSG_MATCH_END = 2;
const int MSG_TEAM_YELLOW = 7;
const int MSG_TEAM_BLUE = 8;

// --- ÉTATS ET VARIABLES ---
enum Page
{
    LOADING,
    MAIN_MENU,
    TEAM_SELECTION,
    MATCH_SETUP,
    MATCH_RUNNING,
    TEST_SERVO,
    TEST_MOTEUR
};
enum Team
{
    NONE,
    BLUE_TEAM,
    YELLOW_TEAM
};

Page current_page = LOADING;
Team selected_team = NONE;
int selected_item = 0; // UNIQUE DÉCLARATION ICI

uint32_t match_start_time = 0;
int score = 0;
const int MATCH_DURATION = 100;

const std::vector<const char *> main_menu_items = {"DEBUT MATCH", "TEST SERVO", "TEST MOTEUR"};
const std::vector<const char *> motor_menu_items = {"LANCER CALIBRATION", "MOTEUR 1", "MOTEUR 2", "MOTEUR 3"};

// --- FONCTIONS MICRO-ROS ---

void envoyer_micro_ros(int valeur)
{
    msg.data = valeur;
    rcl_publish(&publisher, &msg, NULL);
    printf("MICRO-ROS SENT: %d\n", valeur);
}

// Transport USB (doit correspondre aux noms dans pico_usb_transport.c)
extern "C"
{
    struct uxrCustomTransport;
    bool pico_usb_transport_open(struct uxrCustomTransport *transport);
    bool pico_usb_transport_close(struct uxrCustomTransport *transport);
    size_t pico_usb_transport_write(struct uxrCustomTransport *transport, const uint8_t *buf, size_t len, uint8_t *err);
    size_t pico_usb_transport_read(struct uxrCustomTransport *transport, uint8_t *buf, size_t len, int timeout, uint8_t *err);
}
// --- OUTILS DE DESSIN ---

void draw_header(const char *title, Pen text_pen)
{
    graphics.set_pen(text_pen);
    graphics.text(title, Point(20, 15), 220, 3);
    graphics.line(Point(20, 60), Point(220, 60));
}

void draw_item(int display_index, int item_index, const char *label, bool active, bool is_toggle = false)
{
    int y_pos = 70 + (display_index * 55);
    if (item_index == selected_item)
    {
        graphics.set_pen(active && is_toggle ? graphics.create_pen(255, 0, 0) : graphics.create_pen(0, 255, 0));
        graphics.rectangle(Rect(10, y_pos - 5, 220, 50));
        graphics.set_pen(graphics.create_pen(0, 0, 0));
    }
    else
    {
        graphics.set_pen(active && is_toggle ? graphics.create_pen(255, 0, 0) : graphics.create_pen(255, 255, 255));
    }
    graphics.text(label, Point(20, y_pos + 10), 200, 2);
}

int main()
{
    stdio_init_all();
    st7789.set_backlight(255);

    allocator = rcl_get_default_allocator();

    // Configuration Transport USB
    rmw_uros_set_custom_transport(
        true, NULL,
        pico_usb_transport_open,
        pico_usb_transport_close,
        pico_usb_transport_write,
        pico_usb_transport_read);

    gpio_init(LANCEUR_PIN);
    gpio_set_dir(LANCEUR_PIN, GPIO_IN);
    gpio_pull_up(LANCEUR_PIN);

    Pen WHITE = graphics.create_pen(255, 255, 255);
    Pen BLACK = graphics.create_pen(0, 0, 0);
    Pen GREEN = graphics.create_pen(0, 255, 0);
    Pen BLUE = graphics.create_pen(0, 0, 255);
    Pen YELLOW = graphics.create_pen(255, 255, 0);

    int progress = 0;
    bool ros_connected = false;
    Pen current_bg = BLACK;

    while (true)
    {
        graphics.set_pen(current_bg);
        graphics.clear();
        Pen current_text_pen = (selected_team == YELLOW_TEAM) ? BLACK : WHITE;

        if (current_page == LOADING)
        {
            draw_header("BOOT PI 5...", WHITE);
            if (progress < 95)
                progress++;

            // Ping de l'agent Micro-ROS
            if (!ros_connected && rmw_uros_ping_agent(50, 1) == RCL_RET_OK)
            {
                rclc_support_init(&support, 0, NULL, &allocator);
                rclc_node_init_default(&node, "pico_robot", "", &support);
                rclc_publisher_init_default(
                    &publisher, &node,
                    ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32),
                    "pico_cmd");
                ros_connected = true;
            }

            if (ros_connected)
            {
                if (progress < 100)
                    progress++;
                else
                    current_page = MAIN_MENU;
            }
            else
            {
                graphics.set_pen(WHITE);
                graphics.text("Waiting for Pi 5...", Point(30, 190), 200, 2);
            }

            graphics.set_pen(GREEN);
            graphics.rectangle(Rect(30, 150, (progress * 180) / 100, 25));
            sleep_ms(20);
        }

        else if (current_page == MAIN_MENU)
        {
            current_bg = BLACK;
            selected_team = NONE;
            draw_header("MENU PRINCIPAL", WHITE);
            for (int i = 0; i < (int)main_menu_items.size(); i++)
                draw_item(i, i, main_menu_items[i], false);
            if (btn_a.raw())
            {
                selected_item = (selected_item - 1 + 3) % 3;
                sleep_ms(200);
            }
            if (btn_b.raw())
            {
                selected_item = (selected_item + 1) % 3;
                sleep_ms(200);
            }
            if (btn_y.raw())
            {
                if (selected_item == 0)
                    current_page = TEAM_SELECTION;
                else if (selected_item == 1)
                    current_page = TEST_SERVO;
                else if (selected_item == 2)
                    current_page = TEST_MOTEUR;
                selected_item = 0;
                sleep_ms(200);
            }
        }

        else if (current_page == TEAM_SELECTION)
        {
            draw_header("CHOIX EQUIPE", WHITE);
            draw_item(0, 0, "EQUIPE BLEUE", (selected_item == 0));
            draw_item(1, 1, "EQUIPE JAUNE", (selected_item == 1));
            if (btn_a.raw() || btn_b.raw())
            {
                selected_item = 1 - selected_item;
                sleep_ms(200);
            }
            if (btn_y.raw())
            {
                if (selected_item == 0)
                {
                    selected_team = BLUE_TEAM;
                    current_bg = BLUE;
                    envoyer_micro_ros(MSG_TEAM_BLUE);
                }
                else
                {
                    selected_team = YELLOW_TEAM;
                    current_bg = YELLOW;
                    envoyer_micro_ros(MSG_TEAM_YELLOW);
                }
                current_page = MATCH_SETUP;
                selected_item = 0;
                sleep_ms(200);
            }
            if (btn_x.raw())
            {
                current_page = MAIN_MENU;
                sleep_ms(200);
            }
        }

        else if (current_page == MATCH_SETUP)
        {
            Pen txt_c = (selected_team == YELLOW_TEAM) ? BLACK : WHITE;
            draw_header("PREPARATION", txt_c);
            bool tirette = (gpio_get(LANCEUR_PIN) == 1); // TA LOGIQUE

            if (tirette)
            {
                graphics.set_pen(GREEN);
                graphics.text("PRET", Point(85, 120), 200, 5);
                led.set_rgb(0, 0, 255);
            }
            else
            {
                graphics.set_pen(txt_c);
                graphics.text("PLACER TIRETTE", Point(25, 120), 200, 3);
                led.set_rgb(255, 100, 0);
            }

            static bool etait_la = false;
            if (etait_la && !tirette)
            {
                match_start_time = to_ms_since_boot(get_absolute_time());
                envoyer_micro_ros(MSG_MATCH_START);
                current_page = MATCH_RUNNING;
                led.set_rgb(0, 255, 0);
                etait_la = false;
            }
            else
                etait_la = tirette;

            if (btn_x.raw())
            {
                current_page = MAIN_MENU;
                etait_la = false;
                sleep_ms(200);
            }
        }

        else if (current_page == MATCH_RUNNING)
        {
            int rem = MATCH_DURATION - (to_ms_since_boot(get_absolute_time()) - match_start_time) / 1000;
            draw_header("MATCH EN COURS", current_text_pen);
            char buf[32];
            sprintf(buf, "TEMPS: %ds", (rem > 0) ? rem : 0);
            graphics.set_pen(current_text_pen);
            graphics.text(buf, Point(30, 100), 200, 4);
            if (rem == 0)
                envoyer_micro_ros(MSG_MATCH_END);
            if (rem <= 0)
            {
                graphics.set_pen(graphics.create_pen(255, 0, 0));
                graphics.text("FIN !", Point(80, 180), 200, 5);
            }
            if (btn_x.raw())
            {
                current_page = MAIN_MENU;
                sleep_ms(200);
            }
        }

        // --- PAGES TEST SERVO / MOTEUR IDENTIQUES ---
        else if (current_page == TEST_SERVO)
        {
            draw_header("TEST SERVO", WHITE);
            const char *servo_labels[] = {
                "REPOS", "PRENDRE", "POSER", "TOURNER_DD", "TOURNER_DC",
                "TOURNER_GC", "TOURNER_GG", "RANGE_CURSEURS", "BAISSE_CURSEURS", "SALUER"};
            const int servo_values[] = {50, 51, 52, 53, 54, 55, 56, 57, 58, 59};
            int num_items = 10;

            int first_visible = selected_item - 1;
            if (first_visible < 0)
                first_visible = 0;
            if (first_visible > num_items - 3)
                first_visible = num_items - 3;

            for (int i = 0; i < 3 && (first_visible + i) < num_items; i++)
            {
                draw_item(i, first_visible + i, servo_labels[first_visible + i], false);
            }

            if (btn_a.raw())
            {
                selected_item = (selected_item - 1 + num_items) % num_items;
                sleep_ms(200);
            }
            if (btn_b.raw())
            {
                selected_item = (selected_item + 1) % num_items;
                sleep_ms(200);
            }
            if (btn_y.raw())
            {
                envoyer_micro_ros(servo_values[selected_item]);
                sleep_ms(200);
            }
            if (btn_x.raw())
            {
                current_page = MAIN_MENU;
                selected_item = 1;
                sleep_ms(200);
            }
        }

        else if (current_page == TEST_MOTEUR)
        {
            draw_header("TEST MOTEUR", WHITE);
            int num_items = motor_menu_items.size();
            int first_visible = selected_item - 1;
            if (first_visible < 0)
                first_visible = 0;
            if (first_visible > num_items - 3)
                first_visible = num_items - 3;
            if (first_visible < 0)
                first_visible = 0;

            for (int i = 0; i < 3 && (first_visible + i) < num_items; i++)
            {
                draw_item(i, first_visible + i, motor_menu_items[first_visible + i], false);
            }

            if (btn_a.raw())
            {
                selected_item = (selected_item - 1 + num_items) % num_items;
                sleep_ms(200);
            }
            if (btn_b.raw())
            {
                selected_item = (selected_item + 1) % num_items;
                sleep_ms(200);
            }
            if (btn_x.raw())
            {
                current_page = MAIN_MENU;
                selected_item = 2;
                sleep_ms(200);
            }
        }

        st7789.update(&graphics);
    }
    return 0;
}