/**
 * @file
 * @brief Browser download implementation included by SaveDialog.hpp.
 * @ingroup file_access
 */
#pragma once

#include <emscripten.h>

// A Blob takes a snapshot of the supplied bytes before C++ releases the document.
namespace Files::Internal
{
    /// @cond EM_JS_IMPLEMENTATION
    EM_JS_DEPS(saveFile, "$UTF8ToString");

    /**
     * @brief Hand a temporary local URL to the browser during the user's click.
     * @param name Suggested UTF-8 filename.
     * @param data Borrowed Wasm bytes valid until this call returns.
     * @param size Exact byte count, possibly zero.
     * @return True if the download was requested. The browser can still decline it.
     */
    EM_JS(int, toasterDownload, (const char* name, const void* data, size_t size), {
        let url;
        let link;
        try {
            const blob = new Blob([HEAPU8.subarray(data, data + size)], {type: 'application/octet-stream'});
            url = URL.createObjectURL(blob);
            link = document.createElement('a');
            link.download = UTF8ToString(name);
            link.href = url;
            link.hidden = true;
            document.body.appendChild(link);
            link.click();
            return 1;
        } catch (error) {
            console.error(error);
            return 0;
        } finally {
            if (link) link.remove();
            // Give the browser time to consume the URL after the click.
            if (url) setTimeout(() => URL.revokeObjectURL(url), 60000);
        }
    });
    /// @endcond

    /// @brief Request a download immediately and defer the notification to the next collection.
    /// @ingroup file_access
    struct WebSaveRequest : DialogRequest<SaveResult>
    {
        /**
         * @param request Owns delivery until posting the outcome.
         * @param document Suggested download name and bytes copied into the browser Blob.
         */
        static void start(std::unique_ptr<WebSaveRequest> request, Document document, SaveDialog::Options)
        {
            if (toasterDownload(document.name.c_str(), document.contents.data(), document.contents.size()))
                request->finish(SaveResult{DownloadRequested{}});
            else
                request->finish(SaveResult{Error{"Could not request browser download"}});
        }
    };
}
