#include <iostream>
#include <string>
#include <vector>

std::vector<std::string> tokenize(const std::string& str, const std::string& delimiters) {
	std::vector<std::string> tokens;
	size_t start = 0, end;

	while ((end = str.find_first_of(delimiters, start)) != std::string::npos) {
		if (end > start) {
			tokens.push_back(str.substr(start, end - start));
		}
		start = end + 1;
	}

	if (start < str.length()) {
		tokens.push_back(str.substr(start));
	}

	return tokens;
}

int main() {
	// Flush after every std::cout / std:cerr
	std::cout << std::unitbuf;
	std::cerr << std::unitbuf;

	std::string input;

	while (1) {
		std::cout << "$ ";
		std::getline(std::cin, input);

		auto res = tokenize(input, " ");

		if (res[0] == "echo") {
			for (int i = 1; i < res.size(); i++) {
				std::cout << res[i] << ((i == res.size() - 1) ? '\n' : ' ');
			}
		}
		else if (res[0] == "exit") {
			break;
		}
		else if (res[0] == "type") {

			const char* path = std::getenv("PATH");
			auto paths = tokenize(path, ":");
			bool is_find = 0;

			for (auto p : paths) {
				auto tmp = tokenize(p, "/");
				if (tmp.back() == res[1]) {
					is_find = 1;
					std::cout << res[1] << " is " << p << std::endl;
					break;
				}
			}

			if (!is_find) {
				std::cout << res[1] << ": not found" << std::endl;
			}
		}
		else {
			for (int i = 0; i < res.size(); i++) {
				std::cout << res[i] << ((i == res.size() - 1) ? '\0' : ' ');
			}
			std::cout << ": command not found" << std::endl;
		}
	}

	return 0;
}
