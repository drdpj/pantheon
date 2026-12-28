/* The device "pipe:", which joins a program in one box to a program in another. One writes to
   "pipe:results", and the other reads from it. The kernel keeps what is in between.

   A program that reads waits until something has been written, and gets the end of the file once
   the writer has closed its stream and all has been read. A program that writes waits if the pipe
   is full. Escape ends either wait, as it does for the keyboard. A pipe has no length, and there is
   no going back in one. So a program that asks for those gets an error, as with the console. */
#include "box.h"
#include "../../decompile/hardware/hardware.h"
#include "../../decompile/io/io_keyboard.h"
#include "../../decompile/panos/device.h"
#include "../shared/ask.h"

/* The errors of File that fit. The names are ours. */
enum {
    FILE_ILLEGAL_NAME = 0x0B,
    FILE_ALREADY_OPEN = 0x16,
    FILE_TOO_MANY_OPEN = 0x17,
};

static const char device_name[] = "pipe";

/* ---- Streams ---- */

/* The stream's "handle" is the pipe. If "status" has STATUS_HELD_BYTE, one byte has been read and
   left to be read again. It is in "buffer.position". */
enum {
    STATUS_HELD_BYTE = 1u << 8,
};

static bool can_read(const struct stream *stream)
{
    return stream->mode == MODE_INPUT;
}

/* Something has to happen first, in another box. Events are dealt with here, and one can end the
   program. Returns the error of an event that Panos has still to deal with, or 0. */
static result_t wait(void)
{
    if (io_waiting) {
        io_waiting();
    }
    if (handler_event_waiting != 0) {
        return handler_event_error;
    }
    hardware_wait();
    return 0;
}

static result_t end_of_file(struct stream *stream)
{
    stream->status |= STATUS_END;
    return Device_Error(IO_END_OF_FILE);
}

/* Reads as much as there is, up to "room", but at least one byte. Returns how much, or an error. */
static result_t read_some(struct stream *stream, uint8_t *to, uint32_t room)
{
    if ((stream->status & STATUS_HELD_BYTE) != 0) {
        stream->status &= ~(uint32_t)STATUS_HELD_BYTE;
        to[0] = (uint8_t)stream->buffer.position;
        return 1;
    }
    for (;;) {
        const int32_t done = ask(CALL_PIPE_READ, stream->handle, address_of(to), room, 0);

        if (done >= 0) {
            return done;
        }
        const result_t result = done == LATER ? wait() : end_of_file(stream);

        if (result < 0) {
            return result;
        }
    }
}

static result_t read_byte(struct stream *stream, bool take)
{
    uint8_t byte = 0;
    const result_t result = read_some(stream, &byte, 1);

    if (result < 0) {
        return result;
    }
    if (!take) {
        stream->status |= STATUS_HELD_BYTE;
        stream->buffer.position = byte;
    }
    return byte;
}

/* Fills the buffer, unless the end comes first. The stream's parameter becomes how much there was.
 */
static result_t read_block(struct stream *stream, uint8_t *to)
{
    const uint32_t length = stream->parameter;
    uint32_t done = 0;

    while (done < length) {
        const result_t some = read_some(stream, to + done, length - done);

        if (some < 0) {
            stream->parameter = done;
            return some;
        }
        done += (uint32_t)some;
    }
    return 0;
}

static result_t write(const struct stream *stream, const uint8_t *from, uint32_t length)
{
    while (length != 0) {
        const int32_t done = ask(CALL_PIPE_WRITE, stream->handle, address_of(from), length, 0);

        if (done >= 0) {
            from += done;
            length -= (uint32_t)done;
            continue;
        }
        /* If the reader has gone, nobody will read the rest. */
        const result_t result = done == LATER ? wait() : Device_Error(IO_END_OF_FILE);

        if (result < 0) {
            return result;
        }
    }
    return 0;
}

static void describe(const struct stream *stream, struct device_type *type)
{
    type->flags = can_read(stream) ? TYPE_INPUT : TYPE_OUTPUT;
    type->columns = 0;
    type->rows = 0;
}

static void count_available(struct stream *stream)
{
    const int32_t count = ask(CALL_PIPE_COUNT, stream->handle, 0, 0, 0);
    const uint32_t held = (stream->status & STATUS_HELD_BYTE) != 0 ? 1 : 0;

    stream->parameter = held + (count > 0 ? (uint32_t)count : 0);
}

static result_t reading(struct stream *stream, uint32_t function, uintptr_t argument)
{
    switch (function) {
    case STREAM_READ:
        return read_byte(stream, true);
    case STREAM_CURRENT:
        return read_byte(stream, false);
    case STREAM_BLOCK_READ:
        return read_block(stream, (uint8_t *)argument);
    case STREAM_AVAILABLE:
        count_available(stream);
        return 0;
    default:
        return Device_Error(IO_WRONG_OPERATION);
    }
}

static result_t writing(const struct stream *stream, uint32_t function, uintptr_t argument)
{
    const uint8_t byte = (uint8_t)argument;

    switch (function) {
    case STREAM_WRITE:
        return write(stream, &byte, 1);
    case STREAM_BLOCK_WRITE:
        return write(stream, (const uint8_t *)argument, stream->parameter);
    default:
        return Device_Error(IO_WRONG_OPERATION);
    }
}

static result_t pipe_stream(struct stream *stream, uint32_t function, uintptr_t argument)
{
    switch (function) {
    case STREAM_TYPE:
        describe(stream, (struct device_type *)argument);
        return 0;
    case STREAM_CLOSE:
        (void)ask(CALL_PIPE_CLOSE, stream->handle, !can_read(stream), 0, 0);
        return 0;
    case STREAM_FLUSH:
        return 0;
    default:
        return can_read(stream) ? reading(stream, function, argument)
                                : writing(stream, function, argument);
    }
}

/* ---- The driver ---- */

static result_t error(uint32_t code, const char *name, uint32_t count)
{
    return Error_WithText(FACILITY_FILE, code, name, count);
}

static result_t open_stream(const struct find *find, const char *name, uint32_t count)
{
    const uint32_t length = String_LengthC(name, count);
    struct stream *stream = AT(find->stream);

    if (length == 0 || length > PIPE_NAME_SIZE) {
        return error(FILE_ILLEGAL_NAME, name, count);
    }
    if (find->mode != MODE_INPUT && find->mode != MODE_OUTPUT) {
        return Device_Error(IO_WRONG_OPERATION);
    }
    const int32_t pipe =
        ask(CALL_PIPE_OPEN, address_of(name), length, find->mode == MODE_OUTPUT, 0);
    if (pipe < 0) {
        return error(pipe == PIPE_IN_USE ? FILE_ALREADY_OPEN : FILE_TOO_MANY_OPEN, name, count);
    }
    stream->procedure = ADDRESS_OF(pipe_stream);
    stream->mode = find->mode;
    stream->status = 0;
    stream->handle = (uint32_t)pipe;
    return 0;
}

static result_t driver(uint32_t function, const char *name, uint32_t name_count, const char *data,
                       uint32_t data_count, void *parameter)
{
    const struct device_type type = {.flags = TYPE_INPUT | TYPE_OUTPUT, .unknown = 15};

    (void)name;
    (void)name_count;
    switch (function) {
    case DRIVER_ADDED:
    case DRIVER_REMOVED:
        return 0;
    case DRIVER_FIND:
        return open_stream(parameter, data, data_count);
    case DRIVER_TYPE:
        *(struct device_type *)parameter = type;
        return 0;
    default:
        return Device_Error(IO_WRONG_OPERATION);
    }
}

void pipe_device_start(void)
{
    (void)IO_AddDevice(device_name, sizeof device_name - 1, driver);
}
