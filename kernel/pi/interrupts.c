/* What happens when the processor is interrupted: by the timer, a box that calls the kernel, or
   something that a box did wrong. */
#include "../kernel.h"
#include "../../../decompile/pi/pi.h"

void interrupts_happened(struct registers *registers, /* NOLINT(misc-use-internal-linkage) */
                         uint32_t kind);

/* ---- What the processor says ---- */

/* A page that a box touched, and how. */
struct fault {
    uintptr_t address;
    bool was_writing;
    bool has_no_page; /* and isn't something that the box may not do with it */
};

#ifdef __aarch64__

static uint64_t read_reason(void)
{
    uint64_t reason;

    __asm__ volatile("mrs %0, esr_el1" : "=r"(reason));
    return reason;
}

/* boot64.S doesn't know what most of them are. */
static uint32_t find_kind(uint32_t kind)
{
    enum {
        CLASS_SHIFT = 26,
        CLASS_CALL = 0x15,
        CLASS_CODE = 0x20, /* the next number is for the kernel, here and for data */
        CLASS_DATA = 0x24,
    };

    if (kind != 0) {
        return kind;
    }
    const uint32_t class = (uint32_t)(read_reason() >> CLASS_SHIFT);
    if (class == CLASS_CALL) {
        return EXCEPTION_CALL;
    }
    if ((class & ~1u) == CLASS_CODE) {
        return EXCEPTION_CODE;
    }
    return (class & ~1u) == CLASS_DATA ? EXCEPTION_DATA : EXCEPTION_ILLEGAL;
}

static struct fault get_fault(const struct registers *registers, uint32_t kind)
{
    enum {
        WAS_WRITING = 1 << 6,
        STATUS_MASK = 0x3C,
        NO_ENTRY = 0x04, /* in a table of any level */
    };

    const uint64_t reason = read_reason();
    uintptr_t address;

    (void)registers;
    __asm__ volatile("mrs %0, far_el1" : "=r"(address));
    const struct fault fault = {
        .address = address,
        .was_writing = kind == EXCEPTION_DATA && (reason & WAS_WRITING) != 0,
        .has_no_page = (reason & STATUS_MASK) == NO_ENTRY,
    };
    return fault;
}

static bool was_in_kernel(const struct registers *registers)
{
    return (registers->flags & 0xF) != 0;
}

#else

static uint32_t find_kind(uint32_t kind)
{
    return kind;
}

static struct fault get_fault(const struct registers *registers, uint32_t kind)
{
    enum {
        WAS_WRITING = 1 << 11,
        STATUS_MASK = 0x40F,
        NO_ENTRY = 0x5, /* for a megabyte */
        NO_PAGE = 0x7,
    };

    uint32_t reason;
    uintptr_t address = registers->pc;

    if (kind == EXCEPTION_DATA) {
        __asm__ volatile("mrc p15, 0, %0, c5, c0, 0" : "=r"(reason));
        __asm__ volatile("mrc p15, 0, %0, c6, c0, 0" : "=r"(address));
    } else {
        __asm__ volatile("mrc p15, 0, %0, c5, c0, 1" : "=r"(reason));
    }
    const uint32_t status = reason & STATUS_MASK;
    const struct fault fault = {
        .address = address,
        .was_writing = kind == EXCEPTION_DATA && (reason & WAS_WRITING) != 0,
        .has_no_page = status == NO_ENTRY || status == NO_PAGE,
    };
    return fault;
}

static bool was_in_kernel(const struct registers *registers)
{
    enum {
        MODE_MASK = 0x1F,
        MODE_OF_BOX = 0x10,
    };

    return (registers->flags & MODE_MASK) != MODE_OF_BOX;
}

#endif

/* ---- What happened ---- */

void interrupts_take(void)
{
    timer_interrupt(); /* the only one that is allowed. It calls the procedures in drivers.c */
}

/* While this is true, an address that isn't there is only noted. */
static bool is_trying;
static bool has_failed;

bool exception_try(uint32_t offset)
{
    has_failed = false;
    is_trying = true;
    (void)pi_read(offset);
    is_trying = false;
    return !has_failed;
}

static void kernel_exception(struct registers *registers, uint32_t kind)
{
    if (kind == EXCEPTION_DATA && is_trying) {
        has_failed = true;
        registers->pc += 4; /* go on after the instruction */
        return;
    }
    log_number(kind);
    log_number((uint32_t)get_fault(registers, kind).address);
    log_panic("exception in the kernel at", (uint32_t)registers->pc);
}

/* A box did something wrong, or touched a page that it hasn't got yet. */
static void box_exception(struct box *box, uint32_t kind)
{
    if (kind == EXCEPTION_CODE || kind == EXCEPTION_DATA) {
        const struct fault fault = get_fault(&box->registers, kind);

        if (fault.has_no_page && fault.address <= UINT32_MAX &&
            space_prepare(&box->space, (uint32_t)fault.address, 1, fault.was_writing)) {
            return;
        }
    }
    box_interrupt(box, kind, 0);
}

/* boot32.S and boot64.S call this for everything. If a box was going on, this doesn't return. */
void interrupts_happened(struct registers *registers, uint32_t kind)
{
    kind = find_kind(kind);
    if (was_in_kernel(registers)) {
        kernel_exception(registers, kind);
        return;
    }
    box_current->registers = *registers;
    if (kind == EXCEPTION_INTERRUPT) {
        interrupts_take();
    } else if (kind == EXCEPTION_CALL) {
        calls_obey(box_current);
    } else {
        box_exception(box_current, kind);
    }
    schedule_go_on();
}
