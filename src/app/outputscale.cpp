#include "outputscale.h"
#include <QGuiApplication>
#include <QSize>
#include <memory>
#include <vector>
#include <wayland-client.h>

namespace {
struct Output {
    wl_output *handle = nullptr;
    QString name;
    QSize mode;
    bool turned = false;
};
struct State {
    std::vector<std::unique_ptr<Output>> outputs;
};
const wl_output_listener outputListener = {
    .geometry = [](void *d, wl_output *, int, int, int, int, int, const char *, const char *, int transform) { static_cast<Output *>(d)->turned = transform % 2; },
    .mode = [](void *d, wl_output *, uint32_t flags, int w, int h, int) { if (flags & WL_OUTPUT_MODE_CURRENT) static_cast<Output *>(d)->mode = {w, h}; },
    .done = [](void *, wl_output *) {},
    .scale = [](void *, wl_output *, int) {},
    .name = [](void *d, wl_output *, const char *n) { static_cast<Output *>(d)->name = QString::fromUtf8(n); },
    .description = [](void *, wl_output *, const char *) {},
};
const wl_registry_listener registryListener = {
    .global = [](void *d, wl_registry *r, uint32_t id, const char *interface, uint32_t version) {
        if (strcmp(interface, wl_output_interface.name) || version < 4)
            return;
        auto o = std::make_unique<Output>();
        o->handle = static_cast<wl_output *>(wl_registry_bind(r, id, &wl_output_interface, 4));
        wl_output_add_listener(o->handle, &outputListener, o.get());
        static_cast<State *>(d)->outputs.push_back(std::move(o));
    },
    .global_remove = [](void *, wl_registry *, uint32_t) {},
};
}

QHash<QString, QSize> waylandOutputPixels()
{
    QHash<QString, QSize> out;
    auto *app = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (!app || !app->display())
        return out;
    // A queue of our own, so Qt's events are neither consumed nor reordered.
    wl_display *display = app->display();
    wl_event_queue *queue = wl_display_create_queue(display);
    auto *wrapper = static_cast<wl_display *>(wl_proxy_create_wrapper(display));
    wl_proxy_set_queue(reinterpret_cast<wl_proxy *>(wrapper), queue);
    wl_registry *registry = wl_display_get_registry(wrapper);
    wl_proxy_wrapper_destroy(wrapper);
    State state;
    wl_registry_add_listener(registry, &registryListener, &state);
    if (wl_display_roundtrip_queue(display, queue) >= 0)
        wl_display_roundtrip_queue(display, queue);
    for (const auto &o : state.outputs) {
        if (!o->name.isEmpty() && !o->mode.isEmpty())
            out[o->name] = o->turned ? o->mode.transposed() : o->mode;
        wl_output_release(o->handle);
    }
    wl_registry_destroy(registry);
    wl_event_queue_destroy(queue);
    return out;
}
