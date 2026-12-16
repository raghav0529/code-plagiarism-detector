import { useEffect } from "react";

const SITE = "Code plagiarism detector";

/** Names the browser tab after the page, and puts the site's name back on leaving. */
export function useTitle(page: string | undefined) {
  useEffect(() => {
    document.title = page ? `${page} - ${SITE}` : SITE;
    return () => {
      document.title = SITE;
    };
  }, [page]);
}
