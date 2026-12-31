/**
 * @file
 * @brief Browser implementation included by OpenDialog.hpp for Emscripten builds.
 * @ingroup file_access
 */
#pragma once

#include <emscripten.h>

// Only this adapter knows how to transfer a browser File into Wasm memory.
namespace Files::Internal
{
    /// @brief Request retained by the browser until a single terminal callback.
    /// @ingroup file_access
    struct WebOpenRequest : OpenRequest
    {
        /**
         * @brief Launch the picker before transient browser user activation expires.
         * @param request Owned by the browser callback until completion.
         * @param settings Extensions and selection policy. Browsers supply the caption.
         */
        static void start(std::unique_ptr<WebOpenRequest> request, OpenDialog::Options settings);
    };

    /**
     * @brief Reserve the next document before JavaScript copies its bytes.
     * @param request Owned by the active picker.
     * @param name Temporary UTF-8 filename copied immediately.
     * @param size File length already checked against the total budget.
     * @return Writable storage, a non-null success marker for empty files, or null on failure.
     */
    extern "C" EMSCRIPTEN_KEEPALIVE void* toasterOpenBuffer(
        WebOpenRequest* request, const char* name, unsigned size) noexcept
    {
        try
        {
            auto& file = request->documents.emplace_back();
            file.name = name;
            // An empty document succeeds without a copy. Null is reserved for failure.
            if (!size)
                return request;
            file.contents.resize(size);
            return file.contents.data();
        }
        catch (...)
        {
            return nullptr;
        }
    }

    /**
     * @brief Reclaim callback storage exactly once and queue the complete selection.
     * @param data Request originally handed to JavaScript.
     * @param error Temporary diagnostic, or null for selection or dismissal.
     */
    extern "C" EMSCRIPTEN_KEEPALIVE void toasterOpenFinish(WebOpenRequest* data, const char* error) noexcept
    {
        std::unique_ptr<WebOpenRequest> request(data);
        try
        {
            if (error)
                request->finish(OpenResult{Error{error}});
            else if (request->documents.empty())
                request->finish(OpenResult{Cancelled{}});
            else
                request->finish(OpenResult{std::move(request->documents)});
        }
        catch (...)
        {
            request->finish(OpenResult{Error{"Read failed"}});
        }
    }

    /// @cond EM_JS_IMPLEMENTATION
    EM_JS_DEPS(openFiles, "$stackSave,$stackRestore,$stringToUTF8OnStack,$UTF8ToString");

    /**
     * @brief Read files sequentially, transferring each ArrayBuffer directly into its document.
     * @param request Opaque pointer for one picker.
     * @param extensions Comma-separated accept hints copied before returning.
     * @param multiple Whether several files may be selected.
     * @param maxFiles Maximum number of selected files.
     * @param budget Maximum aggregate bytes of this selection.
     */
    EM_JS(void, toasterPickFiles, (void* request, const char* extensions, int multiple, int maxFiles, int budget), {
        const input = document.createElement('input');
        input.type = 'file';
        input.multiple = !!multiple;
        input.accept = UTF8ToString(extensions);
        const finish = (error) => {
            input.onchange = input.oncancel = null;
            input.remove();
            const stack = stackSave();
            try {
                _toasterOpenFinish(request, error ? stringToUTF8OnStack(String(error)) : 0);
            } finally {
                stackRestore(stack);
            }
        };
        input.oncancel = () => finish();
        input.onchange = async () => {
            input.onchange = input.oncancel = null;
            try {
                const files = Array.from(input.files);
                if (files.length > maxFiles)
                    throw Error('Too many selected files');
                for (const file of files) {
                    if (file.size > budget)
                        throw Error('Selection exceeds the total file size limit');
                    budget -= file.size;
                }
                for (const file of files) {
                    const bytes = new Uint8Array(await file.arrayBuffer());
                    if (bytes.length !== file.size)
                        throw Error('Incomplete read');
                    const stack = stackSave();
                    try {
                        const dest = _toasterOpenBuffer(request, stringToUTF8OnStack(file.name), bytes.length);
                        if (!dest)
                            throw Error('Cannot allocate file buffer');
                        if (bytes.length)
                            HEAPU8.set(bytes, dest);
                    } finally {
                        stackRestore(stack);
                    }
                }
            } catch (error) {
                finish(error);
                return;
            }
            finish();
        };
        try {
            input.hidden = true;
            document.body.appendChild(input);
            if (input.showPicker)
                input.showPicker();
            else
                input.click();
        } catch (error) {
            finish(error);
        }
    });

    /// @endcond

    inline void WebOpenRequest::start(std::unique_ptr<WebOpenRequest> request, OpenDialog::Options settings)
    {
        std::string accept;
        for (const auto& filter : settings.filters)
            for (const auto& extension : filter.extensions)
                if (!extension.empty())
                    accept += (accept.empty() ? "." : ",.") + extension;
        toasterPickFiles(request.release(), accept.c_str(), settings.allowMultiple,
                         OpenDialog::maxFiles, OpenDialog::maxBytes);
    }
}
