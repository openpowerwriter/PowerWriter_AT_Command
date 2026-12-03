import { useEffect, useReducer, useState } from "react";
import { getLanguage, Language, setLanguage, subscribeLanguage, t } from "./i18n";

export function useI18n(): {
  language: Language;
  setLanguage: (language: Language) => void;
  t: (text: string, params?: Record<string, string | number>) => string;
} {
  const [language, setLanguageState] = useState<Language>(getLanguage());
  const [, forceRender] = useReducer((value: number) => value + 1, 0);
  useEffect(() => subscribeLanguage((next) => {
    setLanguageState(next);
    // The same language is notified again after its JSON dictionary finishes
    // loading; force a render so the newly loaded strings are applied.
    forceRender();
  }), []);
  return {
    language,
    setLanguage,
    t,
  };
}
