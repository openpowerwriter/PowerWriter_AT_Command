import { useEffect, useState } from "react";
import { getTheme, Theme, subscribeTheme, toggleTheme } from "./theme";

export function useTheme(): { theme: Theme; toggle: () => void } {
  const [theme, setThemeState] = useState<Theme>(getTheme());
  useEffect(() => subscribeTheme(setThemeState), []);
  return { theme, toggle: toggleTheme };
}
